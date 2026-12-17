#include "ChorusProcessor.h"

namespace lrc::chorus
{
    using namespace lrc::dsp;

    // ---------------------------------------------------------------------------------
    // Algorithm tables
    // ---------------------------------------------------------------------------------
    namespace
    {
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
            false, 0.0f };

        const AlgorithmConfig ensembleConfig {
            "Ensemble", 6,
            { { 0.74f, 1.00f, 0.00f, -1.0f },
              { 1.24f, 0.89f, 0.50f,  1.0f },
              { 0.92f, 1.12f, 0.17f, -0.6f },
              { 1.08f, 0.94f, 0.67f,  0.6f },
              { 0.83f, 1.07f, 0.33f, -0.2f },
              { 1.15f, 1.19f, 0.83f,  0.2f } },
            LfoShape::sine,
            3.5f,
            0.022f,
            0.6f,
            1.5f,
            13000.0f,
            0.12f,     // faint fast vibrato per voice (ensemble shimmer)
            false, 0.0f };

        const AlgorithmConfig dimensionConfig {
            "Dimension", 2,
            { { 1.0f, 1.0f, 0.0f, -1.0f },
              { 1.0f, 1.0f, 0.5f,  1.0f } },
            LfoShape::roundedTriangle,
            1.2f,
            0.012f,
            0.25f,     // little feedback
            0.0f,      // no drift: stability is the point
            11000.0f,
            0.0f,
            true, 150.0f };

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
            return s == LfoShape::sine ? twoPi : 6.0f;
        }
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
        StateVariableFilter highCut[2], lowCut[2], sideHigh;
        float fbState[2] {};

        Smoother rate, depth, delay, feedback, spread, chanOffset, color, lowCutHz, highCutHz, drift, excursion;

        // control-rate values
        float rateMult[maxVoices] {}, delayMult[maxVoices] {}, gain[2][maxVoices] {}, norm[2] { 1, 1 };
        float excMax = 1.0f, colorDrive = 1.0f, colorBias = 0.0f, colorOffset = 0.0f, colorAmount = 0.0f;
        float width = 1.0f;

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
            sideHigh.setCutoff (sr, cfg.sideHighpassHz > 0 ? cfg.sideHighpassHz : 20.0f, 0.7071f);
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
            }
            sideHigh.reset();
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
            }
            sideHigh.reset();
            setTargets (t);
            for (auto* s : { &rate, &depth, &delay, &feedback, &spread, &chanOffset, &color,
                             &lowCutHz, &highCutHz, &drift })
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
            chanOffset.setTarget (cfg.complementaryPair ? 0.0f : t.phaseCycles * t.spread01);
            color.setTarget (t.color01);
            lowCutHz.setTarget (t.lowCutHz);
            highCutHz.setTarget (t.highCutHz);
            drift.setTarget (t.drift01 * cfg.driftScale);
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
            const float vib = cfg.vibratoAmountMs * depthCurve (d01);
            // Never let a voice reach the write position.
            exc = std::max (0.0f, std::min (exc, centre * minDelayMult - minDelayMs - vib));
            excursion.setTarget (exc);

            width = sp * 1.4f;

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
                fbState[0] = softClip (fbHigh[0].highpass (fbLow[0].lowpass (a)));
                fbState[1] = softClip (fbHigh[1].highpass (fbLow[1].lowpass (b)));
                a = lowCut[0].highpass (highCut[0].lowpass (builtIn[0].lowpass (a)));
                b = lowCut[1].highpass (highCut[1].lowpass (builtIn[1].lowpass (b)));
                const float mid  = 0.5f * (a + b);
                const float side = sideHigh.highpass (0.5f * (a - b));
                outL = mid + width * side;
                outR = mid - width * side;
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
                fbState[c] = softClip (fbHigh[c].highpass (fbLow[c].lowpass (mean[c] * invN)));
                wet[c] = lowCut[c].highpass (highCut[c].lowpass (builtIn[c].lowpass (wet[c] * norm[c])));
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

        Targets t { parameters.get (pRate), parameters.get (pDepth) * 0.01f, parameters.get (pDelay),
                    parameters.get (pFeedback) * 0.01f, parameters.get (pSpread) * 0.01f,
                    parameters.get (pLowCut), parameters.get (pHighCut), parameters.get (pDrift) * 0.01f,
                    parameters.get (pPhase) / 360.0f, parameters.get (pColor) * 0.01f };
        for (auto& e : engines) e->activate (t);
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
        return f;
    }

    double ChorusProcessor::getTailSeconds() const noexcept
    {
        const auto& cfg = getAlgorithmConfig ((Algorithm) std::clamp ((int) parameters.get (pAlgorithm), 0, 2));
        const double longest = parameters.get (pDelay) * 1.3 * 0.001 + cfg.maxExcursionMs * 0.001;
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
        Targets t { rateHz, parameters.get (pDepth) * 0.01f, parameters.get (pDelay),
                    parameters.get (pFeedback) * 0.01f, parameters.get (pSpread) * 0.01f,
                    parameters.get (pLowCut), parameters.get (pHighCut), parameters.get (pDrift) * 0.01f,
                    parameters.get (pPhase) / 360.0f, parameters.get (pColor) * 0.01f };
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
