#include "ChorusProcessor.h"

namespace lrc::chorus
{
    using namespace lrc::dsp;

    // ---------------------------------------------------------------------------------
    // Algorithm tables
    // ---------------------------------------------------------------------------------
    namespace
    {
        // The Ensemble unit's output level: 1 = the measured levels (white noise comes out
        // about 1.5 dB quieter, pink noise a little louder: the voice is band-limited).
        constexpr float ensembleLevel = 1.0f;

        const AlgorithmConfig classicConfig {
            "Classic", 3,
            { { 1.00f, 1.000f, 0.00f,  0.0f },
              { 0.82f, 1.063f, 0.33f, -1.0f },
              { 1.18f, 0.941f, 0.67f,  1.0f } },
            LfoShape::sine,
            5.0f,      // max excursion (ms)
            0.035f,    // ~60 cents peak at full depth
            1.0f,      // full feedback range
            1.0f,      // drift
            9500.0f,   // gentle built-in roll-off, like a bucket-brigade chorus
            0.0f,      // no vibrato
            false, 0.0f,
            0.0f, 0.0f, 3, 0.0f,   // no BBD band limit
            0.0f,
            0.0f, 0.0f, -1.0f };

        // In the spirit of a classic 70s ensemble pedal: one bucket-brigade line. Measured
        // on a reference model of the unit (white noise, tools/measure.py): the voice
        // sweeps 1.8 - 4.3 ms with a triangle LFO, the line is band-limited like a third-order
        // low-pass at about 5 kHz (-6 dB at 6 kHz, -22 dB at 12 kHz) with a gentle low cut
        // near 100 Hz (in its dual mode a gentler top: refitted below). The unit's Intensity
        // control sets the LFO rate (0.4 - 2.9 Hz). In its
        // two-pedal (dual) mode each side is the pedal's output: the direct sound at 0.61 and
        // the voice at +3.3 dB (at 500 Hz), 7.6 dB above it, the two sides' sweeps a quarter
        // cycle apart (delay tracks uncorrelated). The Delay control's 14 ms default lands the
        // voice at 3 ms; Depth 50 % gives the unit's sweep (1.25 ms * 0.5^-1.4 = 3.3 ms).
        const AlgorithmConfig ensembleConfig {
            "Ensemble", 1,
            { { 0.214f, 1.0f, 0.0f, 0.0f } },
            LfoShape::roundedTriangle,
            3.3f,      // +-1.25 ms (the unit) at 50 % depth
            0.03f,
            0.3f,      // the pedal has no feedback control; a little is allowed
            0.5f,      // slight analog LFO drift
            20000.0f,  // no extra roll-off: the BBD filter below is the tone
            0.0f,      // no vibrato
            false, 0.0f,
            // The voice's filters, fitted to the dual-mode measurement (re 500 Hz: -2.6 dB at
            // 4 kHz, -9.6 at 8k, -13.6 at 10k, -17.9 at 12k; fit within 0.3 dB): a Q 0.52
            // section at 6 kHz and a pole at 15.5 kHz, a gentler top than the first fit
            // (which lost the voice's air above 8 kHz), and a low cut at 160 Hz (the dual
            // mode's voice is lighter in the bass than the first fit's 100 Hz).
            6000.0f, 15500.0f, 3, 160.0f,
            0.0f,
            0.61f * ensembleLevel, 1.46f * ensembleLevel,   // the unit's output (see above)
            0.25f,                // a quarter cycle between the sides at full Spread
            0.52f,
            55.0f };              // the unit's direct sound: one-pole low cut at 55 Hz (measured)

        const AlgorithmConfig dimensionConfig {
            "Dimension", 2,
            { { 1.0f, 1.0f, 0.0f, -1.0f },
              { 1.0f, 1.0f, 0.5f,  1.0f } },
            LfoShape::roundedTriangle,
            2.5f,      // measured: up to +-2.3 ms (button 2), +-1.45 ms (3 and 4), +-1.6 ms (1)
            0.015f,
            0.25f,     // little feedback
            0.0f,      // no drift: stability is the point
            20000.0f,  // no extra roll-off: the BBD filter below is the tone
            0.0f,
            true, 150.0f,
            9000.0f, 0.0f, 6, 0.0f,   // measured: flat to 8 kHz, then a steep anti-alias filter
            0.6f,               // cross-feed k at full Spread (see the Dimension matrix below)
            0.0f, 0.0f, -1.0f };

        constexpr int controlInterval = 16;     // samples between control-rate updates
        constexpr float minDelayMs = 0.35f;     // closest a voice may get to "now"
        constexpr float maxLineMs = 80.0f;      // 40 ms * 1.24 * drift + excursion + margin

        float depthCurve (float depth01) noexcept
        {
            // A little more resolution at low depths, where chorus is most often used.
            return std::pow (std::clamp (depth01, 0.0f, 1.0f), 1.4f);
        }

        float slopeFactor (LfoShape s) noexcept
        {
            // Max |d/dphase| of the shape: pitch deviation = excursion * rate * slope
            return s == LfoShape::sine ? twoPi : 4.0f / 0.925f;
        }
    }

    const DimensionButtonSetting* dimensionButtonSetting (int mask) noexcept
    {
        // rate, centre, excursion (the measured sweep; the centre 0.1 ms short for the
        // BBD filter's own delay), cross-feed, wet trim
        static const DimensionButtonSetting table[8] = {
            { 0.27f, 7.57f, 1.59f, 0.40f, 0.620f },   // 1     (and 1+2)
            { 0.27f, 4.98f, 2.30f, 0.60f, 0.550f },   // 2
            { 0.56f, 5.01f, 1.45f, 0.40f, 0.680f },   // 3
            { 0.56f, 5.02f, 1.46f, 0.85f, 0.850f },   // 4     (and 3+4)
            { 0.36f, 7.58f, 1.60f, 0.45f, 0.620f },   // 1+3   (and 1+2+3)
            { 0.36f, 4.94f, 2.31f, 0.45f, 0.640f },   // 2+3
            { 0.36f, 7.59f, 1.60f, 0.95f, 0.820f },   // 1+4   (and every other combination with 1 and 4)
            { 0.36f, 4.97f, 2.33f, 0.95f, 0.820f },   // 2+4   (and 2+3+4)
        };
        mask &= 15;
        if (mask == 0) return nullptr;
        const bool b1 = mask & 1, b2 = mask & 2, b4 = mask & 8;
        const bool slow = b1 || b2, fast = (mask & 12) != 0;
        if (! fast) return &table[b1 ? 0 : 1];
        if (! slow) return &table[b4 ? 3 : 2];
        if (b4)     return &table[b1 ? 6 : 7];
        return &table[b1 ? 4 : 5];
    }

    const AlgorithmConfig& getAlgorithmConfig (Algorithm a) noexcept
    {
        switch (a)
        {
            case Algorithm::ensemble:  return ensembleConfig;
            case Algorithm::dimension: return dimensionConfig;
            case Algorithm::classic:
            default:                   return classicConfig;
        }
    }

    const EffectDescriptor ChorusProcessor::descriptor { "lrc.chorus", "Krusning", 1 };

    // ---------------------------------------------------------------------------------
    // Per-block targets shared by all engines
    // ---------------------------------------------------------------------------------
    struct Targets
    {
        float rateHz, depth01, delayMs, feedback, spread01, lowCutHz, highCutHz,
              drift01, phaseCycles, color01;
        // Dimension buttons: a fixed excursion (< 0 = from Depth), cross-feed (< -1 = from
        // Spread) and wet trim
        float excursionMs = -1.0f, crossfeed = -2.0f, wetTrim = 1.0f;
    };

    // ---------------------------------------------------------------------------------
    // One algorithm's complete processing state
    // ---------------------------------------------------------------------------------
    struct ChorusProcessor::Engine
    {
        explicit Engine (const AlgorithmConfig& c) : cfg (c) {}

        const AlgorithmConfig& cfg;
        double sr = 48000.0;
        DelayLine lines[2];
        Lfo lfo[maxVoices], vibrato;
        Drift rateDrift[maxVoices], delayDrift[maxVoices];
        OnePole builtIn[2], fbLow[2], fbHigh[2];
        StateVariableFilter highCut[2], lowCut[2], sideHigh, sideHigh2, bbd[2][3];
        OnePole bbdPole[2], bbdLowCut[2], dryLowCut[2];
        float fbState[2] {};

        Smoother rate, depth, delay, feedback, spread, chanOffset, color, lowCutHz, highCutHz, drift, excursion,
                 crossK, trim;
        float excOverride = -1.0f;

        // control-rate values
        float rateMult[maxVoices] {}, delayMult[maxVoices] {}, gain[2][maxVoices] {}, norm[2] { 1, 1 };
        float excMax = 1.0f, colorDrive = 1.0f, colorBias = 0.0f, colorOffset = 0.0f, colorAmount = 0.0f;
        float width = 1.0f, midGain = 1.0f;

        void prepare (double sampleRate, std::uint64_t seed)
        {
            sr = sampleRate;
            const int lineSamples = (int) std::ceil (maxLineMs * 0.001 * sr) + 8;
            for (auto& l : lines) l.prepare (lineSamples);
            for (int k = 0; k < maxVoices; ++k)
            {
                lfo[k].prepare (sr);
                rateDrift[k].prepare (sr, seed + (std::uint64_t) (k * 2 + 1) * 0x9E3779B97F4A7C15ull);
                delayDrift[k].prepare (sr, seed + (std::uint64_t) (k * 2 + 2) * 0x9E3779B97F4A7C15ull);
            }
            vibrato.prepare (sr);
            rate.prepare (sr, 120.0f);  depth.prepare (sr, 60.0f);   delay.prepare (sr, 250.0f);
            feedback.prepare (sr, 40.0f); spread.prepare (sr, 60.0f); chanOffset.prepare (sr, 80.0f);
            color.prepare (sr, 60.0f);  lowCutHz.prepare (sr, 40.0f); highCutHz.prepare (sr, 40.0f);
            drift.prepare (sr, 100.0f); excursion.prepare (sr, 25.0f);
            crossK.prepare (sr, 60.0f); trim.prepare (sr, 60.0f);
            // Side high-pass: two 2nd-order stages (24 dB/oct), so the bass stays centred even at
            // the full width
            sideHigh.setCutoff (sr, cfg.sideHighpassHz > 0 ? cfg.sideHighpassHz : 20.0f, 0.7071f);
            sideHigh2.setCutoff (sr, cfg.sideHighpassHz > 0 ? cfg.sideHighpassHz : 20.0f, 0.7071f);
            // Band limit: 3rd order = one pole + a second-order section (Q bbdQ), 6th order = Butterworth in three sections
            const float bbdHz = cfg.bbdLowpassHz > 0 ? std::min (cfg.bbdLowpassHz, (float) (sr * 0.45)) : 20000.0f;
            const float q3[3] = { 1.0f, 0.7071f, 0.7071f }, q6[3] = { 0.5176f, 0.7071f, 1.9319f };
            for (int c = 0; c < 2; ++c)
            {
                for (int k = 0; k < 3; ++k) bbd[c][k].setCutoff (sr, bbdHz, cfg.bbdOrder == 6 ? q6[k] : (k == 0 ? cfg.bbdQ : q3[k]));
                dryLowCut[c].setCutoff (sr, cfg.unitDryLowCutHz > 0 ? cfg.unitDryLowCutHz : 10.0f);
                bbdPole[c].setCutoff (sr, cfg.bbdPoleHz > 0 ? std::min (cfg.bbdPoleHz, (float) (sr * 0.45)) : bbdHz);
                bbdLowCut[c].setCutoff (sr, cfg.bbdHighpassHz > 0 ? cfg.bbdHighpassHz : 10.0f);
            }
            for (int c = 0; c < 2; ++c)
            {
                builtIn[c].setCutoff (sr, cfg.builtInLowpassHz);
                fbHigh[c].setCutoff (sr, 30.0f);
            }
            reset();
        }

        void reset() noexcept
        {
            for (auto& l : lines) l.reset();
            for (int c = 0; c < 2; ++c)
            {
                builtIn[c].reset(); fbLow[c].reset(); fbHigh[c].reset();
                highCut[c].reset(); lowCut[c].reset(); fbState[c] = 0.0f;
                for (auto& f : bbd[c]) f.reset();
                bbdPole[c].reset(); bbdLowCut[c].reset(); dryLowCut[c].reset();
            }
            sideHigh.reset();
            sideHigh2.reset();
            for (int k = 0; k < maxVoices; ++k) lfo[k].setPhase (cfg.voices[k].phase);
            vibrato.setPhase (0.0);
        }

        // Called when the engine becomes audible: clear the recursive state (the lines
        // keep their primed input history) and jump the smoothers to their targets.
        void activate (const Targets& t) noexcept
        {
            for (int c = 0; c < 2; ++c)
            {
                builtIn[c].reset(); fbLow[c].reset(); fbHigh[c].reset();
                highCut[c].reset(); lowCut[c].reset(); fbState[c] = 0.0f;
                for (auto& f : bbd[c]) f.reset();
                bbdPole[c].reset(); bbdLowCut[c].reset(); dryLowCut[c].reset();
            }
            sideHigh.reset();
            sideHigh2.reset();
            setTargets (t);
            for (auto* s : { &rate, &depth, &delay, &feedback, &spread, &chanOffset, &color,
                             &lowCutHz, &highCutHz, &drift, &crossK, &trim })
                s->reset (s->getTarget());
            control (0);
            excursion.reset (excursion.getTarget());
        }

        void setTargets (const Targets& t) noexcept
        {
            rate.setTarget (t.rateHz);
            depth.setTarget (t.depth01);
            delay.setTarget (t.delayMs);
            feedback.setTarget (t.feedback * cfg.feedbackScale);
            spread.setTarget (t.spread01);
            chanOffset.setTarget (cfg.complementaryPair ? 0.0f
                                  : (cfg.channelOffset >= 0.0f ? cfg.channelOffset : t.phaseCycles) * t.spread01);
            color.setTarget (t.color01);
            lowCutHz.setTarget (t.lowCutHz);
            highCutHz.setTarget (t.highCutHz);
            drift.setTarget (t.drift01 * cfg.driftScale);
            excOverride = t.excursionMs;
            crossK.setTarget (t.crossfeed >= -1.0f ? t.crossfeed : -1.0f + t.spread01 * (1.0f + cfg.sideWidth));
            trim.setTarget (t.wetTrim);
        }

        // Control-rate update (every `controlInterval` samples).
        void control (int n) noexcept
        {
            const float f   = rate.skip (n);
            const float d01 = depth.skip (n);
            const float sp  = spread.skip (n);
            const float dr  = drift.skip (n);
            const float col = color.skip (n);
            const float centre = delay.getCurrent();

            float maxRateMult = 0.0f, minDelayMult = 10.0f;
            for (int k = 0; k < cfg.numVoices; ++k)
            {
                const auto& v = cfg.voices[k];
                const float rd = dr > 0.0f ? rateDrift[k].advance (0.11f + 0.017f * (float) k, std::max (1, n)) : 0.0f;
                const float dd = dr > 0.0f ? delayDrift[k].advance (0.07f + 0.013f * (float) k, std::max (1, n)) : 0.0f;
                rateMult[k]  = v.rateFactor * (1.0f + 0.05f * dr * rd);
                delayMult[k] = v.delayFactor * (1.0f + 0.035f * dr * dd);
                maxRateMult  = std::max (maxRateMult, rateMult[k]);
                minDelayMult = std::min (minDelayMult, delayMult[k]);

                // Equal-power pan, scaled so a centred voice has gain 1 on both sides.
                const float theta = (v.pan * sp + 1.0f) * pi * 0.25f;
                gain[0][k] = std::cos (theta) * 1.41421356f;
                gain[1][k] = std::sin (theta) * 1.41421356f;
            }
            for (int c = 0; c < 2; ++c)
            {
                float s = 0.0f;
                for (int k = 0; k < cfg.numVoices; ++k) s += gain[c][k] * gain[c][k];
                norm[c] = s > 1.0e-6f ? 1.0f / std::sqrt (s) : 0.0f;
            }

            // Excursion: limited both by the algorithm's maximum and by a maximum pitch
            // deviation, so fast rates do not turn into an out-of-tune vibrato.
            const float pitchCapMs = 1000.0f * cfg.maxPitchDeviation
                                     / (slopeFactor (cfg.shape) * std::max (0.01f, f * maxRateMult));
            excMax = std::min (cfg.maxExcursionMs, pitchCapMs);
            float exc = depthCurve (d01) * excMax;
            if (excOverride >= 0.0f)
            {
                // Dimension buttons: the unit's measured sweep
                exc = excOverride;
                excMax = std::max (excMax, excOverride);
            }
            const float vib = cfg.vibratoAmountMs * depthCurve (d01);
            // Never let a voice reach the write position.
            exc = std::max (0.0f, std::min (exc, centre * minDelayMult - minDelayMs - vib));
            excursion.setTarget (exc);

            // Dimension: L = a - k b, R = b - k a (the second voice inverted, measured), with k
            // from -1 (Spread 0: both sides a + b, mono) to sideWidth at full Spread, or set by
            // the buttons. Written as mid / side so the side can be high-passed (bass stays
            // centred), and scaled by 1 / sqrt(1 + k^2) to keep the broadband level.
            {
                const float k = crossK.skip (n);
                const float level = 1.0f / std::sqrt (1.0f + k * k);
                midGain = (1.0f - k) * level;
                width = (1.0f + k) * level;
            }

            // Analog colour: gentle asymmetric saturation (0 = bit-exact linear).
            colorAmount = col;
            colorDrive  = 1.0f + 1.2f * col;
            colorBias   = 0.12f * col;
            colorOffset = softClip (colorBias * colorDrive);

            const float lc = lowCutHz.skip (n), hc = highCutHz.skip (n);
            for (int c = 0; c < 2; ++c)
            {
                lowCut[c].setCutoff (sr, lc, 0.7071f);
                highCut[c].setCutoff (sr, hc, 0.7071f);
                fbLow[c].setCutoff (sr, std::min (hc, cfg.builtInLowpassHz));
            }
        }

        // One bucket-brigade line's band limit (and low cut) on channel c
        float bbdFilter (int c, float x) noexcept
        {
            if (cfg.bbdLowpassHz <= 0.0f) return x;
            if (cfg.bbdOrder == 6)
                x = bbd[c][2].lowpass (bbd[c][1].lowpass (bbd[c][0].lowpass (x)));
            else
                x = bbd[c][0].lowpass (bbdPole[c].lowpass (x));
            return cfg.bbdHighpassHz > 0.0f ? bbdLowCut[c].highpass (x) : x;
        }

        float colorize (float x) const noexcept
        {
            if (colorAmount <= 0.0001f) return x;
            const float y = (softClip ((x + colorBias) * colorDrive) - colorOffset) / colorDrive;
            return x + (y - x) * std::min (1.0f, colorAmount * 2.0f);
        }

        // Keeps the delay lines filled while the engine is silent.
        void prime (float l, float r) noexcept
        {
            lines[0].push (l);
            lines[1].push (r);
        }

        void processSample (float inL, float inR, float& outL, float& outR) noexcept
        {
            const float fb = feedback.next();
            const float centreMs = delay.next();
            const float co = chanOffset.next();
            const float exc = excursion.next();
            const float msToSamples = (float) (sr * 0.001);
            const float centre = centreMs * msToSamples;
            const float excS = exc * msToSamples;
            const float f = rate.getCurrent();

            lines[0].push (colorize (inL + fb * fbState[0]));
            lines[1].push (colorize (inR + fb * fbState[1]));

            if (cfg.complementaryPair)
            {
                // Dimension: one LFO, the second voice in exact anti-phase.
                lfo[0].advance (f * rateMult[0]);
                const float m = lfo[0].value (cfg.shape);
                float a = lines[0].read (centre * delayMult[0] + excS * m);
                float b = lines[1].read (centre * delayMult[1] - excS * m);
                a = bbdFilter (0, a);
                b = bbdFilter (1, b);
                fbState[0] = softClip (fbHigh[0].highpass (fbLow[0].lowpass (a)));
                fbState[1] = softClip (fbHigh[1].highpass (fbLow[1].lowpass (b)));
                a = lowCut[0].highpass (highCut[0].lowpass (builtIn[0].lowpass (a)));
                b = lowCut[1].highpass (highCut[1].lowpass (builtIn[1].lowpass (b)));
                const float mid  = 0.5f * (a + b);
                const float side = sideHigh2.highpass (sideHigh.highpass (0.5f * (a - b)));
                const float tr = trim.next();
                outL = tr * (midGain * mid + width * side);
                outR = tr * (midGain * mid - width * side);
                return;
            }

            float wet[2] {}, mean[2] {};
            float vibS = 0.0f;
            double vibPhase = 0.0;
            if (cfg.vibratoAmountMs > 0.0f)
            {
                vibrato.advance (std::clamp (f * 6.3f, 3.0f, 9.0f));
                vibPhase = vibrato.getPhase();
                vibS = cfg.vibratoAmountMs * depthCurve (depth.getCurrent()) * msToSamples;
            }

            const float invN = 1.0f / (float) cfg.numVoices;
            for (int k = 0; k < cfg.numVoices; ++k)
            {
                lfo[k].advance (f * rateMult[k]);
                const float d = centre * delayMult[k];
                for (int c = 0; c < 2; ++c)
                {
                    const double off = (c == 0 ? -0.5 : 0.5) * (double) co;
                    float pos = d + excS * lfo[k].value (cfg.shape, off);
                    if (vibS > 0.0f)
                        pos += vibS * fastSinCycles (vibPhase + (double) k * invN + off);
                    const float v = lines[c].read (pos);
                    wet[c]  += gain[c][k] * v;
                    mean[c] += v;
                }
            }

            for (int c = 0; c < 2; ++c)
            {
                if (cfg.bbdLowpassHz > 0.0f)
                {
                    // One bucket-brigade line (single-voice configurations): band-limit the
                    // line's output, which feeds both the wet path and the feedback.
                    mean[c] = bbdFilter (c, mean[c]);
                    wet[c] = gain[c][0] * mean[c];
                }
                fbState[c] = softClip (fbHigh[c].highpass (fbLow[c].lowpass (mean[c] * invN)));
                wet[c] = lowCut[c].highpass (highCut[c].lowpass (builtIn[c].lowpass (wet[c] * norm[c])));
            }
            if (cfg.unitDry > 0.0f)
            {
                // The pedal's output on each side: direct sound plus the voice.
                const float dl = cfg.unitDryLowCutHz > 0.0f ? dryLowCut[0].highpass (inL) : inL;
                const float dr = cfg.unitDryLowCutHz > 0.0f ? dryLowCut[1].highpass (inR) : inR;
                outL = cfg.unitDry * dl + cfg.unitVoice * wet[0];
                outR = cfg.unitDry * dr + cfg.unitVoice * wet[1];
                return;
            }
            outL = wet[0];
            outR = wet[1];
        }
    };

    // ---------------------------------------------------------------------------------

    ChorusProcessor::ChorusProcessor() : parameters (registry())
    {
        engines[0] = std::make_unique<Engine> (classicConfig);
        engines[1] = std::make_unique<Engine> (ensembleConfig);
        engines[2] = std::make_unique<Engine> (dimensionConfig);
    }

    ChorusProcessor::~ChorusProcessor() = default;

    float ChorusProcessor::effectiveRate (float rateHz, bool sync, int division, double bpm) noexcept
    {
        if (sync && bpm > 1.0)
        {
            const auto& d = divisions[std::clamp (division, 0, numDivisions - 1)];
            return (float) std::clamp (bpm / 60.0 / d.quarters, 0.01, 12.0);
        }
        return rateHz;
    }

    void ChorusProcessor::prepare (const ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0 ? spec.sampleRate : 48000.0;
        maxBlock = std::max (1, spec.maxBlockSize);
        for (int i = 0; i < numAlgorithms; ++i)
            engines[(size_t) i]->prepare (sampleRate, driftSeed + (std::uint64_t) i * 7919u);
        algorithmFade.prepare (sampleRate, 40.0f);
        frame.prepare (sampleRate);
        prepared = true;
        reset();
    }

    void ChorusProcessor::reset() noexcept
    {
        if (! prepared) return;
        for (auto& e : engines) e->reset();
        activeEngine = std::clamp ((int) parameters.get (pAlgorithm), 0, numAlgorithms - 1);
        fadingEngine = -1;
        algorithmFade.reset (1.0f);
        frame.reset (frameParameters());

        const Targets t = makeTargets (parameters.get (pRate));
        for (auto& e : engines) e->activate (t);
    }

    Targets ChorusProcessor::makeTargets (float rateHz) const noexcept
    {
        Targets t { rateHz, parameters.get (pDepth) * 0.01f, parameters.get (pDelay),
                    parameters.get (pFeedback) * 0.01f, parameters.get (pSpread) * 0.01f,
                    parameters.get (pLowCut), parameters.get (pHighCut), parameters.get (pDrift) * 0.01f,
                    parameters.get (pPhase) / 360.0f, parameters.get (pColor) * 0.01f };
        // The Dimension buttons only reach the Dimension engine (each engine gets the same
        // targets; the others ignore crossfeed and trim, and these values are Dimension's).
        if ((int) parameters.get (pAlgorithm) == (int) Algorithm::dimension)
        {
            const int mask = dimensionButtonMask ([this] (int i) { return parameters.get (i); });
            if (const auto* b = dimensionButtonSetting (mask))
            {
                t.rateHz = b->rateHz;
                t.delayMs = b->centreMs;
                t.feedback = 0.0f;            // the unit has no feedback
                t.excursionMs = b->excursionMs;
                t.crossfeed = b->crossfeed;
                t.wetTrim = b->wetTrim;
            }
        }
        return t;
    }

    FrameParameters ChorusProcessor::frameParameters() const noexcept
    {
        FrameParameters f;
        f.mix01 = parameters.get (pMix) * 0.01f;
        f.outputDb = parameters.get (pOutput);
        f.bypassed = isBypassed();
        f.bandOn = parameters.get (pBandOn) >= 0.5f;
        f.bandSolo = parameters.get (pBandSolo) >= 0.5f;
        f.bandLowHz = parameters.get (pBandLow);
        f.bandHighHz = parameters.get (pBandHigh);
        f.autoGain = parameters.get (pAutoGain) >= 0.5f;
        f.delta = parameters.get (pDelta) >= 0.5f;
        return f;
    }

    double ChorusProcessor::getTailSeconds() const noexcept
    {
        const auto& cfg = getAlgorithmConfig ((Algorithm) std::clamp ((int) parameters.get (pAlgorithm), 0, 2));
        const double longest = std::max (10.0f, parameters.get (pDelay)) * 1.3 * 0.001 + cfg.maxExcursionMs * 0.001;
        const double fb = std::abs (parameters.get (pFeedback) * 0.01 * cfg.feedbackScale);
        if (fb < 0.01) return longest + 0.05;
        // Time for the feedback to decay by 80 dB, plus the filters' ring-out.
        return longest * std::log (1.0e-4) / std::log (fb) + 0.05;
    }

    void ChorusProcessor::process (float* const* channels, int numChannels, int numSamples,
                                   const TransportInfo& transport) noexcept
    {
        if (! prepared || numSamples <= 0 || numChannels <= 0 || channels == nullptr) return;
        ScopedFlushDenormals noDenormals;

        // --- read parameters (once per block) ---------------------------------------
        const int algo = std::clamp ((int) parameters.get (pAlgorithm), 0, numAlgorithms - 1);
        const float rateHz = effectiveRate (parameters.get (pRate), parameters.get (pSync) >= 0.5f,
                                            (int) parameters.get (pDivision), transport.bpm);
        const Targets t = makeTargets (rateHz);
        frame.setTargets (frameParameters());

        // Start a crossfade when the algorithm changes (one at a time; a further change
        // during a fade is picked up when the current fade has finished).
        if (algo != activeEngine && fadingEngine < 0)
        {
            fadingEngine = activeEngine;
            activeEngine = algo;
            engines[(size_t) activeEngine]->activate (t);
            algorithmFade.reset (0.0f);
            algorithmFade.setTarget (1.0f);
        }
        for (auto& e : engines) e->setTargets (t);

        Engine& active = *engines[(size_t) activeEngine];
        Engine* fading = fadingEngine >= 0 ? engines[(size_t) fadingEngine].get() : nullptr;

        float* left  = channels[0];
        float* right = numChannels > 1 ? channels[1] : nullptr;

        for (int start = 0; start < numSamples; start += controlInterval)
        {
            const int n = std::min (controlInterval, numSamples - start);
            active.control (n);
            if (fading != nullptr) fading->control (n);
            frame.beginControlBlock (n);

            for (int i = start; i < start + n; ++i)
            {
                const auto s = frame.input (left[i], right != nullptr ? right[i] : left[i]);

                float wetL = 0.0f, wetR = 0.0f;
                active.processSample (s.wetL, s.wetR, wetL, wetR);
                if (fading != nullptr)
                {
                    float fl = 0.0f, fr = 0.0f;
                    fading->processSample (s.wetL, s.wetR, fl, fr);
                    const float x = algorithmFade.next();
                    const float gIn = std::sin (x * pi * 0.5f), gOut = std::cos (x * pi * 0.5f);
                    wetL = wetL * gIn + fl * gOut;
                    wetR = wetR * gIn + fr * gOut;
                }
                for (int e = 0; e < numAlgorithms; ++e)
                    if (e != activeEngine && e != fadingEngine)
                        engines[(size_t) e]->prime (s.wetL, s.wetR);

                float oL = 0.0f, oR = 0.0f;
                frame.output (s, wetL, wetR, oL, oR);
                if (right != nullptr) { left[i] = oL; right[i] = oR; }
                else                  { left[i] = 0.5f * (oL + oR); }
            }

            frame.endControlBlock();

            if (fading != nullptr && ! algorithmFade.isActive())
            {
                fadingEngine = -1;
                fading = nullptr;
            }
        }

        // Extra output channels (if any) are cleared rather than left untouched.
        for (int c = 2; c < numChannels; ++c)
            for (int i = 0; i < numSamples; ++i) channels[c][i] = 0.0f;

        publishVisuals();
    }

    void ChorusProcessor::publishVisuals() noexcept
    {
        const Engine& e = *engines[(size_t) activeEngine];
        const auto& cfg = e.cfg;
        constexpr auto relaxed = std::memory_order_relaxed;

        frame.publish (visual);
        visual.algorithm.store (activeEngine, relaxed);
        visual.numVoices.store (cfg.numVoices, relaxed);
        visual.excursionMs.store (e.excursion.getCurrent(), relaxed);
        visual.maxExcursionMs.store (e.excMax, relaxed);
        visual.channelOffset.store (e.chanOffset.getCurrent(), relaxed);
        visual.delayMs.store (e.delay.getCurrent(), relaxed);
        visual.feedback.store (e.feedback.getCurrent(), relaxed);
        visual.spread.store (e.spread.getCurrent(), relaxed);
        visual.baseRateHz.store (e.rate.getCurrent(), relaxed);

        for (int k = 0; k < cfg.numVoices; ++k)
        {
            auto& v = visual.voices[k];
            // Dimension's second voice runs half a cycle from the first (one shared LFO).
            const double ph = cfg.complementaryPair ? e.lfo[0].getPhase() + (double) cfg.voices[k].phase
                                                    : e.lfo[k].getPhase();
            v.phase.store ((float) (ph - std::floor (ph)), relaxed);
            v.rateHz.store (e.rate.getCurrent() * e.rateMult[cfg.complementaryPair ? 0 : k], relaxed);
            v.centreMs.store (e.delay.getCurrent() * e.delayMult[k], relaxed);
            v.pan.store (cfg.voices[k].pan * e.spread.getCurrent(), relaxed);
        }

        visual.blockCounter.fetch_add (1, relaxed);
    }
}
