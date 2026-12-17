#include "DelayProcessor.h"
#include <complex>
#include <limits>

namespace lrc::delay
{
    using namespace lrc::dsp;

    // ---------------------------------------------------------------------------------
    // Algorithm tables
    // ---------------------------------------------------------------------------------
    namespace
    {
        const AlgorithmConfig tapeConfig {
            "Tape", true,
            6500.0f,     // tape bandwidth: every pass gets a little darker
            40.0f,       // head bump / no DC in the loop
            0.30f,       // tape always saturates a little
            0.0040f,     // wow: 0.4 % pitch at Mod 100 %
            0.0012f,     // flutter: 0.12 %
            0.55f, 6.8f,
            false, 0.0f };

        const AlgorithmConfig digitalConfig {
            "Digital", false,
            0.0f, 0.0f,  // nothing built in: the repeats are exact copies
            0.0f,
            0.0025f,     // gentle chorus on the repeats at Mod 100 %
            0.0f,
            0.9f, 0.0f,
            false, 0.0f };

        const AlgorithmConfig diffuseConfig {
            "Diffuse", false,
            9000.0f, 60.0f,
            0.08f,
            0.0f, 0.0f,  // its movement is in the diffusers
            0.0f, 0.0f,
            true, 0.0f };   // the L/R diffusers differ, which already spreads the repeats

        constexpr int controlInterval = 16;
        constexpr float maxLineMs = maxTimeMs + maxOffsetMs + 40.0f;   // + modulation margin
        constexpr float headFadeMs = 50.0f;      // Digital / Diffuse: crossfade to a new time
        constexpr float tapeGlideMs = 120.0f;    // Tape: time constant of the head glide
        constexpr float tapeMaxRate = 0.6f;      // Tape: largest head speed change (pitch 0.4x .. 1.6x)
        constexpr float freezeFadeMs = 80.0f;
        constexpr int numDiffusers = 4;
        constexpr float diffuserMs[2][numDiffusers] { { 4.3f, 7.1f, 11.9f, 17.3f }, { 4.7f, 6.7f, 12.7f, 16.1f } };
        constexpr float diffuserLfoHz[numDiffusers] { 0.31f, 0.43f, 0.57f, 0.71f };
        constexpr float maxDiffuserGain = 0.7f;

        // Linear up to full scale, then a soft knee towards 2.0 (+6 dBFS). It only acts on
        // signals that are already too loud, so normal repeats pass unchanged.
        float safetyLimit (float x) noexcept
        {
            const float a = std::abs (x);
            if (a <= 1.0f) return x;
            const float e = a - 1.0f;
            return std::copysign (1.0f + e / (1.0f + e), x);
        }

        // Lo-Fi: anti-alias low-pass, sample-and-hold at a lower rate, then quantise.
        struct Crusher
        {
            OnePole antiAlias;
            float phase = 1.0f, held = 0.0f;

            void reset() noexcept { antiAlias.reset(); phase = 1.0f; held = 0.0f; }
            float process (float x, float increment, float step) noexcept
            {
                const float y = antiAlias.lowpass (x);
                phase += increment;
                if (phase >= 1.0f)
                {
                    phase -= 1.0f;
                    held = std::round (y / step) * step;
                }
                return held;
            }
        };

        // Shift: two read taps sweeping through a 60 ms grain buffer, half a grain apart,
        // with sin^2 / cos^2 windows (they sum to exactly 1, so the gain stays <= 1). A tap
        // jumps back only where its window is zero.
        struct PitchShifter
        {
            DelayLine line;
            float phase = 0.0f, grain = 2880.0f;

            void prepare (double sr)
            {
                grain = (float) (0.06 * sr);
                line.prepare ((int) grain + 8);
            }
            void reset() noexcept { line.reset(); phase = 0.0f; }
            float process (float x, float ratio) noexcept
            {
                line.push (x);
                phase += (1.0f - ratio) / grain;
                phase -= std::floor (phase);
                float other = phase + 0.5f;
                if (other >= 1.0f) other -= 1.0f;
                const float w = std::sin (pi * phase);
                const float a = line.read (1.0f + phase * grain), b = line.read (1.0f + other * grain);
                return a * w * w + b * (1.0f - w * w);
            }
        };

        // Tilt filter for Tone: a one-pole split, the high or the low part turned down.
        // Gain <= 1 at every frequency, so it can never make the loop unstable.
        struct ToneFilter
        {
            OnePole split;
            float lowWeight = 1.0f, highWeight = 1.0f;
            bool active = false;

            void set (double sr, float tone) noexcept
            {
                active = tone != 0.0f;
                if (tone < 0.0f) { split.setCutoff (sr, 1200.0f); lowWeight = 1.0f; highWeight = 1.0f - 0.9f * -tone; }
                else             { split.setCutoff (sr, 500.0f);  lowWeight = 1.0f - 0.85f * tone; highWeight = 1.0f; }
            }
            float process (float x) noexcept
            {
                const float l = split.lowpass (x);
                return active ? lowWeight * l + highWeight * (x - l) : x;
            }
            void reset() noexcept { split.reset(); }
        };
    }

    float loopFilterResponseDb (Algorithm a, float lowCutHz, float highCutHz, float tone, float hz, double sr) noexcept
    {
        using C = std::complex<double>;
        const auto& cfg = getAlgorithmConfig (a);
        const double w = std::tan (pi * std::min ((double) hz, 0.4999 * sr) / sr);
        // s / wc of the bilinear filter with its cutoff pre-warped (as the DSP's filters)
        auto s = [&] (double fc) { return C (0.0, w / std::tan (pi * std::clamp (fc, 1.0, 0.49 * sr) / sr)); };
        auto lp2 = [&] (double fc) { const C x = s (fc); return 1.0 / (x * x + x * std::sqrt (2.0) + 1.0); };
        auto hp2 = [&] (double fc) { const C x = s (fc); return x * x / (x * x + x * std::sqrt (2.0) + 1.0); };

        C h = 1.0;
        tone = std::clamp (tone, -1.0f, 1.0f);
        if (tone != 0.0f)
        {
            const double split = tone < 0.0f ? 1200.0 : 500.0;
            const double lowW = tone < 0.0f ? 1.0 : 1.0 - 0.85 * tone, highW = tone < 0.0f ? 1.0 - 0.9 * -tone : 1.0;
            const C l = 1.0 / (1.0 + s (split));
            h *= highW + (lowW - highW) * l;
        }
        constexpr double fadeOctaves = 0.3219;   // as in the engine
        const double lowAmount = std::clamp (std::log2 (lowCutHz / 20.0) / fadeOctaves, 0.0, 1.0);
        const double highAmount = std::clamp (std::log2 (20000.0 / highCutHz) / fadeOctaves, 0.0, 1.0);
        h *= 1.0 + lowAmount * (hp2 (lowCutHz) - 1.0);
        h *= 1.0 + highAmount * (lp2 (std::min ((double) highCutHz, 0.45 * sr)) - 1.0);
        if (cfg.loopLowpassHz > 0)  h *= lp2 (std::min ((double) cfg.loopLowpassHz, 0.49 * sr));
        if (cfg.loopHighpassHz > 0) h *= s (cfg.loopHighpassHz) / (1.0 + s (cfg.loopHighpassHz));
        return (float) (20.0 * std::log10 (std::max (std::abs (h), 1.0e-6)));
    }

    const AlgorithmConfig& getAlgorithmConfig (Algorithm a) noexcept
    {
        switch (a)
        {
            case Algorithm::digital: return digitalConfig;
            case Algorithm::diffuse: return diffuseConfig;
            case Algorithm::tape:
            default:                 return tapeConfig;
        }
    }

    const EffectDescriptor DelayProcessor::descriptor { "lrc.delay", "Eko", 1 };

    // ---------------------------------------------------------------------------------
    // Per-block targets shared by all engines
    // ---------------------------------------------------------------------------------
    struct DelayProcessor::Targets
    {
        float timeMs, offsetMs, feedback01, tone, mod01, width01, lowCutHz, highCutHz, drive01, diffusion01;
        float lofi01, shiftSemitones;
        bool freeze;
    };

    // ---------------------------------------------------------------------------------
    // One algorithm's complete processing state
    // ---------------------------------------------------------------------------------
    struct DelayProcessor::Engine
    {
        explicit Engine (const AlgorithmConfig& c) : cfg (c) {}

        const AlgorithmConfig& cfg;
        double sr = 48000.0;
        DelayLine lines[2];

        // Read heads (positions in samples, "D" = the repeat comes D samples later)
        float targetPos[2] { 1000, 1000 };
        float tapePos[2] { 1000, 1000 };                         // Tape
        float headA[2] { 1000, 1000 }, headB[2] { 1000, 1000 };  // Digital / Diffuse
        float headFade = 0.0f, headFadeStep = 0.01f;
        bool headFading = false;
        float glideCoeff = 0.0f;
        float headLead = 0.0f;     // Tape: the head bandwidth delays a transient by this much
        bool holdTime = false;

        // Loop processing
        ToneFilter tone[2];
        StateVariableFilter lowCut[2], highCut[2], builtInLow[2];
        OnePole builtInHigh[2];
        float lowCutAmount = 0.0f, highCutAmount = 0.0f;   // 0 = out of the loop, 1 = fully in
        DelayLine diffuserLines[2][numDiffusers];
        float diffuserBase[2][numDiffusers] {};
        Lfo diffuserLfo[numDiffusers];

        // Modulation
        Lfo wow, flutter;
        Drift wowDrift;
        float wowExc = 0.0f, flutterExc = 0.0f, driftValue = 0.0f;

        Smoother feedback, mod, drive, diffusion, stereo, pingPong, lowCutLog, highCutLog, toneSm;
        Ramp freeze;

        // Lo-Fi and Shift (1.1). Both always run, so switching them in never meets stale or
        // empty buffers (a shifter started from silence reads the edge where the sound begins).
        Crusher crush[2];
        PitchShifter shifter[2];
        Smoother lofiSm, shiftAmount, shiftSemis;
        float crushWeight = 0.0f, crushIncrement = 1.0f, crushStep = 1.0e-5f, shiftMix = 0.0f, shiftRatio = 1.0f;

        // control-rate values
        float saturation = 0.0f, satGain = 1.0f, satBias = 0.0f, satOffset = 0.0f, satMix = 0.0f;
        float diffGain = 0.0f, rotC = 1.0f, rotS = 0.0f;

        void prepare (double sampleRate, std::uint64_t seed)
        {
            sr = sampleRate;
            const int lineSamples = (int) std::ceil (maxLineMs * 0.001 * sr) + 8;
            for (auto& l : lines) l.prepare (lineSamples);
            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < numDiffusers; ++k)
                {
                    diffuserLines[c][k].prepare ((int) std::ceil (diffuserMs[c][k] * 1.1f * 0.001 * sr) + 8);
                    diffuserBase[c][k] = std::round ((float) (diffuserMs[c][k] * 0.001 * sr));   // whole samples: lossless when still
                }
            for (int k = 0; k < numDiffusers; ++k) diffuserLfo[k].prepare (sr);
            wow.prepare (sr); flutter.prepare (sr);
            wowDrift.prepare (sr, seed);
            feedback.prepare (sr, 30.0f); mod.prepare (sr, 80.0f); drive.prepare (sr, 40.0f);
            diffusion.prepare (sr, 60.0f); stereo.prepare (sr, 40.0f); pingPong.prepare (sr, 60.0f);
            lowCutLog.prepare (sr, 40.0f); highCutLog.prepare (sr, 40.0f); toneSm.prepare (sr, 40.0f);
            freeze.prepare (sr, freezeFadeMs);
            lofiSm.prepare (sr, 40.0f); shiftAmount.prepare (sr, 30.0f); shiftSemis.prepare (sr, 60.0f);
            for (auto& s : shifter) s.prepare (sr);
            headFadeStep = (float) (1.0 / std::max (1.0, headFadeMs * 0.001 * sr));
            glideCoeff = (float) (1.0 - std::exp (-1.0 / (tapeGlideMs * 0.001 * sr)));
            // A 2-pole Butterworth low-pass peaks an impulse 1.1107 / w0 later: the tape head
            // reads that much early so the repeat still lands on the set time.
            headLead = cfg.tapeHead && cfg.loopLowpassHz > 0
                         ? (float) (1.1107 / (twoPi * (double) cfg.loopLowpassHz) * sr) : 0.0f;
            for (int c = 0; c < 2; ++c)
            {
                builtInLow[c].setCutoff (sr, cfg.loopLowpassHz > 0 ? cfg.loopLowpassHz : 20000.0f, 0.7071f);
                builtInHigh[c].setCutoff (sr, cfg.loopHighpassHz > 0 ? cfg.loopHighpassHz : 10.0f);
            }
            rotC = std::cos (cfg.stereoRotation);
            rotS = std::sin (cfg.stereoRotation);
            reset();
        }

        void clearLoopState() noexcept
        {
            for (int c = 0; c < 2; ++c)
            {
                tone[c].reset(); lowCut[c].reset(); highCut[c].reset();
                builtInLow[c].reset(); builtInHigh[c].reset();
                for (auto& d : diffuserLines[c]) d.reset();
                crush[c].reset();
                shifter[c].reset();
            }
        }

        void reset() noexcept
        {
            for (auto& l : lines) l.reset();
            clearLoopState();
            wow.setPhase (0.0); flutter.setPhase (0.25);
            for (int k = 0; k < numDiffusers; ++k) diffuserLfo[k].setPhase (0.17 * k);
        }

        float samplesFor (float ms) const noexcept
        {
            // Whole samples for the crossfading heads (exact repeats), fractional for tape.
            const float s = (float) (ms * 0.001 * sr);
            return std::max (2.0f, cfg.tapeHead ? s - headLead : std::round (s));
        }

        void setTargets (const Targets& t) noexcept
        {
            const float f01 = t.freeze ? 1.0f : 0.0f;
            freeze.setTarget (f01);
            holdTime = t.freeze || freeze.getCurrent() > 0.0f;
            if (! holdTime)
            {
                targetPos[0] = samplesFor (t.timeMs + std::max (0.0f, -t.offsetMs));
                targetPos[1] = samplesFor (t.timeMs + std::max (0.0f, t.offsetMs));
            }
            feedback.setTarget (t.feedback01 * maxLoopGain);
            mod.setTarget (t.mod01);
            drive.setTarget (t.drive01);
            diffusion.setTarget (t.diffusion01);
            stereo.setTarget (std::clamp (t.width01 * 2.0f, 0.0f, 1.0f));
            pingPong.setTarget (std::clamp (t.width01 * 2.0f - 1.0f, 0.0f, 1.0f));
            lowCutLog.setTarget (std::log (t.lowCutHz));
            highCutLog.setTarget (std::log (t.highCutHz));
            toneSm.setTarget (t.tone);
            lofiSm.setTarget (t.lofi01);
            shiftAmount.setTarget (t.shiftSemitones != 0.0f ? 1.0f : 0.0f);
            if (t.shiftSemitones != 0.0f) shiftSemis.setTarget (t.shiftSemitones);   // 0: fade out at the last interval
        }

        // Called when the engine becomes audible: clear the recursive state (the lines
        // keep their primed input history), put the heads on target, jump the smoothers.
        void activate (const Targets& t) noexcept
        {
            clearLoopState();
            freeze.reset (t.freeze ? 1.0f : 0.0f);
            setTargets (t);
            for (auto* s : { &feedback, &mod, &drive, &diffusion, &stereo, &pingPong, &lowCutLog, &highCutLog, &toneSm,
                             &lofiSm, &shiftAmount, &shiftSemis })
                s->reset (s->getTarget());
            for (int c = 0; c < 2; ++c) tapePos[c] = headA[c] = headB[c] = targetPos[c];
            headFading = false;
            headFade = 0.0f;
            control (0);
        }

        // Control-rate update (every `controlInterval` samples).
        void control (int n) noexcept
        {
            const float m = mod.skip (n);
            const float dr = drive.skip (n);
            const float tn = toneSm.skip (n);
            const float lc = std::exp (lowCutLog.skip (n)), hc = std::exp (highCutLog.skip (n));
            diffGain = maxDiffuserGain * diffusion.skip (n);

            // The cut filters always run (their state stays current). Near the ends of their
            // ranges they are faded out of the loop (Low Cut 25 -> 20 Hz, High Cut 16 -> 20 kHz),
            // so at the very ends the neutral loop is an exact copy, and moving into the
            // range never switches a filter's phase shift in at once.
            constexpr float fadeOctaves = 0.3219f;   // log2 (1.25)
            // The amounts glide too (20 ms): the knob may cross the fade zone in a moment.
            float lowTarget = std::clamp (std::log2 (lc / 20.0f) / fadeOctaves, 0.0f, 1.0f);
            float highTarget = std::clamp (std::log2 (20000.0f / hc) / fadeOctaves, 0.0f, 1.0f);
            auto snap = [] (float v) { return v < 1.0e-3f ? 0.0f : v > 0.999f ? 1.0f : v; };   // exp/log round-off
            lowTarget = snap (lowTarget);
            highTarget = snap (highTarget);
            const float k = n > 0 ? 1.0f - std::exp (-(float) n / (0.02f * (float) sr)) : 1.0f;
            lowCutAmount += (lowTarget - lowCutAmount) * k;
            highCutAmount += (highTarget - highCutAmount) * k;
            if (std::abs (lowTarget - lowCutAmount) < 1.0e-4f) lowCutAmount = lowTarget;
            if (std::abs (highTarget - highCutAmount) < 1.0e-4f) highCutAmount = highTarget;
            for (int c = 0; c < 2; ++c)
            {
                lowCut[c].setCutoff (sr, lc, 0.7071f);
                highCut[c].setCutoff (sr, std::min (hc, 0.45f * (float) sr), 0.7071f);
                tone[c].set (sr, tn);
            }

            // Saturation: the algorithm's base amount plus Drive (0 = bit-exact linear).
            saturation = std::min (1.0f, cfg.baseSaturation + dr * (1.0f - cfg.baseSaturation));
            satGain = 1.0f + 3.0f * saturation;
            satBias = cfg.tapeHead ? 0.06f * saturation : 0.0f;   // tape: a touch of even harmonics
            satOffset = softClip (satBias * satGain);
            satMix = std::min (1.0f, saturation * 2.0f);

            // Lo-Fi: 0 % = not in the signal at all; the effect fades in over the first 20 %.
            // The hold rate falls from 24 kHz to 3 kHz, the depth from 16 to 6 bits.
            const float lf = lofiSm.skip (n);
            crushWeight = lf > 0.0f ? std::min (1.0f, lf * 5.0f) : 0.0f;
            const float holdHz = std::min (24000.0f * std::pow (0.125f, lf), 0.5f * (float) sr);
            crushIncrement = holdHz / (float) sr;
            crushStep = std::exp2 (1.0f - (16.0f - 10.0f * lf));
            for (auto& cr : crush) cr.antiAlias.setCutoff (sr, holdHz * 0.45f);

            shiftMix = shiftAmount.skip (n);
            shiftRatio = std::exp2 (shiftSemis.skip (n) / 12.0f);

            // Modulation depth from a pitch deviation: excursion = deviation / (2 pi f).
            const float samplesPerSecond = (float) sr;
            wowExc = cfg.wowHz > 0 ? cfg.wowDeviation * m / (twoPi * cfg.wowHz) * samplesPerSecond : 0.0f;
            flutterExc = cfg.flutterHz > 0 ? cfg.flutterDeviation * m / (twoPi * cfg.flutterHz) * samplesPerSecond : 0.0f;
            driftValue = cfg.tapeHead ? wowDrift.advance (0.23f, std::max (1, n)) : 0.0f;
        }

        float saturate (float x) const noexcept
        {
            if (satMix <= 0.0f) return x;
            const float y = (softClip ((x + satBias) * satGain) - satOffset) / satGain;
            return x + (y - x) * satMix;
        }

        // Keeps the delay lines filled while the engine is silent.
        void prime (float l, float r) noexcept
        {
            lines[0].push (l);
            lines[1].push (r);
        }

        float readTape (int c, float modOffset) const noexcept
        {
            return lines[c].read (tapePos[c] + modOffset - 1.0f);
        }

        float readHeads (int c, float modOffset) const noexcept
        {
            const float a = lines[c].read (headA[c] + modOffset - 1.0f);
            if (! headFading) return a;
            const float b = lines[c].read (headB[c] + modOffset - 1.0f);
            const float x = headFade * pi * 0.5f;
            return a * std::cos (x) + b * std::sin (x);
        }

        void advanceHeads() noexcept
        {
            if (cfg.tapeHead)
            {
                for (int c = 0; c < 2; ++c)
                {
                    const float diff = targetPos[c] - tapePos[c];
                    if (std::abs (diff) < 1.0e-3f) { tapePos[c] = targetPos[c]; continue; }
                    tapePos[c] += std::clamp (diff * glideCoeff, -tapeMaxRate, tapeMaxRate);
                }
                return;
            }
            if (headFading)
            {
                headFade += headFadeStep;
                if (headFade >= 1.0f)
                {
                    headFading = false;
                    headFade = 0.0f;
                    headA[0] = headB[0];
                    headA[1] = headB[1];
                }
            }
            else if (headA[0] != targetPos[0] || headA[1] != targetPos[1])
            {
                headB[0] = targetPos[0];
                headB[1] = targetPos[1];
                headFading = true;
                headFade = 0.0f;
            }
        }

        float diffuse (int c, float x, float modAmount) noexcept
        {
            if (diffGain <= 0.0f) return x;
            for (int k = 0; k < numDiffusers; ++k)
            {
                const float lfo = diffuserLfo[k].value (LfoShape::sine, c == 0 ? 0.0 : 0.5);
                const float d = diffuserBase[c][k] * (1.0f + 0.06f * modAmount * lfo);
                auto& line = diffuserLines[c][k];
                const float delayed = line.read (d - 1.0f);
                const float w = x + diffGain * delayed;
                line.push (flushDenormal (w));
                x = delayed - diffGain * w;
            }
            return x;
        }

        float loopFilters (int c, float x) noexcept
        {
            x = tone[c].process (x);
            const float hp = lowCut[c].highpass (x);
            if (lowCutAmount > 0.0f) x += (hp - x) * lowCutAmount;
            const float lp = highCut[c].lowpass (x);
            if (highCutAmount > 0.0f) x += (lp - x) * highCutAmount;
            if (cfg.loopLowpassHz > 0)  x = builtInLow[c].lowpass (x);
            if (cfg.loopHighpassHz > 0) x = builtInHigh[c].highpass (x);
            return x;
        }

        // loopScale: 1 normally; during an algorithm crossfade the incoming engine's loop
        // fades in and the outgoing one's fades out, so neither delay line ever gets a seam
        // (an idle engine's line holds the plain input, see prime()).
        void processSample (float inL, float inR, float& outL, float& outR, float loopScale = 1.0f) noexcept
        {
            const float fz = freeze.next();
            const float fb = feedback.next();
            const float st = stereo.next();
            const float pp = pingPong.next();
            const float m = mod.getCurrent();

            // Width: mono -> stereo on the way in; ping-pong feeds the mono sum to the left
            // line only and lets the feedback matrix bounce it between the sides.
            float lineL = inL, lineR = inR;
            if (st != 1.0f || pp != 0.0f)
            {
                const float mono = 0.5f * (inL + inR);
                lineL = mono + st * (inL - mono);
                lineR = mono + st * (inR - mono);
                lineL += pp * (mono - lineL);
                lineR *= 1.0f - pp;
                if (loopScale != 1.0f)   // fading in or out: meet prime()'s plain input
                {
                    lineL = inL + (lineL - inL) * loopScale;
                    lineR = inR + (lineR - inR) * loopScale;
                }
            }

            // --- read ---------------------------------------------------------------
            float r[2];
            if (cfg.tapeHead)
            {
                wow.advance (cfg.wowHz * (1.0f + 0.15f * driftValue));
                flutter.advance (cfg.flutterHz);
                const float off = wowExc * (0.75f * wow.value (LfoShape::sine) + 0.25f * driftValue)
                                + flutterExc * flutter.value (LfoShape::sine);
                r[0] = readTape (0, off);
                r[1] = readTape (1, off);
            }
            else
            {
                float offL = 0.0f, offR = 0.0f;
                if (wowExc > 0.0f)
                {
                    wow.advance (cfg.wowHz);
                    offL = wowExc * (1.0f + wow.value (LfoShape::sine));          // never shorter than the time
                    offR = wowExc * (1.0f + wow.value (LfoShape::sine, 0.25));
                }
                r[0] = readHeads (0, offL);
                r[1] = readHeads (1, offR);
            }
            advanceHeads();

            // --- loop processing ------------------------------------------------------
            float p[2], q[2];
            if (cfg.diffuser) for (auto& l : diffuserLfo) l.advance (diffuserLfoHz[&l - diffuserLfo]);
            for (int c = 0; c < 2; ++c)
            {
                const float filtered = loopFilters (c, r[c]);
                p[c] = fz > 0.0f ? filtered + (r[c] - filtered) * fz : filtered;   // Freeze: unfiltered loop
                q[c] = cfg.diffuser ? diffuse (c, p[c], m * (1.0f - fz)) : p[c];   // Freeze: still diffusers, no loss
            }
            if (cfg.stereoRotation != 0.0f)
            {
                const float a = q[0], b = q[1];
                q[0] = rotC * a + rotS * b;
                q[1] = rotC * b - rotS * a;
            }
            float f0 = q[0], f1 = q[1];
            if (pp > 0.0f)
            {
                f0 = q[0] + pp * (q[1] - q[0]);
                f1 = q[1] + pp * (q[0] - q[1]);
            }

            // Shift: every pass goes round shifted (the first repeat is still the original).
            // Frozen loops keep their pitch.
            {
                const float s0 = shifter[0].process (f0, shiftRatio), s1 = shifter[1].process (f1, shiftRatio);
                const float k = shiftMix * (1.0f - fz);
                if (k > 0.0f)
                {
                    f0 += (s0 - f0) * k;
                    f1 += (s1 - f1) * k;
                }
            }

            // --- write ----------------------------------------------------------------
            const float loopGain = (fz > 0.0f ? fb + (1.0f - fb) * fz : fb) * loopScale;
            const float inGain = 1.0f - fz * loopScale;
            float w0 = inGain * lineL + loopGain * f0;
            float w1 = inGain * lineR + loopGain * f1;
            // Colouring on the way in (saturation, Lo-Fi): faded out while frozen (a frozen
            // loop must not keep degrading) and with the loop during algorithm crossfades.
            const float colour = (1.0f - fz) * loopScale;
            if (satMix > 0.0f)
            {
                w0 += (saturate (w0) - w0) * colour;
                w1 += (saturate (w1) - w1) * colour;
            }
            {
                const float c0 = crush[0].process (w0, crushIncrement, crushStep);
                const float c1 = crush[1].process (w1, crushIncrement, crushStep);
                const float k = crushWeight * colour;
                if (k > 0.0f)
                {
                    w0 += (c0 - w0) * k;
                    w1 += (c1 - w1) * k;
                }
            }
            lines[0].push (flushDenormal (safetyLimit (sanitise (w0))));
            lines[1].push (flushDenormal (safetyLimit (sanitise (w1))));

            // --- output (the repeats as heard: after the loop filters) ----------------
            float wl = p[0], wr = p[1];
            if (st != 1.0f)
            {
                const float mid = 0.5f * (wl + wr), side = 0.5f * (wl - wr) * st;
                wl = mid + side;
                wr = mid - side;
            }
            outL = safetyLimit (wl);   // filter overshoot on a line at its limit stays bounded too
            outR = safetyLimit (wr);
        }

        float currentTimeMs (int c) const noexcept
        {
            const float pos = cfg.tapeHead ? tapePos[c] : (headFading && headFade > 0.5f ? headB[c] : headA[c]);
            return (float) (pos * 1000.0 / sr);
        }
    };

    // ---------------------------------------------------------------------------------

    DelayProcessor::DelayProcessor() : parameters (registry())
    {
        engines[0] = std::make_unique<Engine> (tapeConfig);
        engines[1] = std::make_unique<Engine> (digitalConfig);
        engines[2] = std::make_unique<Engine> (diffuseConfig);
    }

    DelayProcessor::~DelayProcessor() = default;

    DelayProcessor::Targets DelayProcessor::readTargets (const TransportInfo& transport) const noexcept
    {
        Targets t;
        t.timeMs = effectiveTimeMs (parameters.get (pTime), parameters.get (pSync) >= 0.5f,
                                    (int) parameters.get (pDivision), transport.bpm);
        t.offsetMs = parameters.get (pOffset);
        t.feedback01 = parameters.get (pFeedback) * 0.01f;
        t.tone = parameters.get (pTone) * 0.01f;
        t.mod01 = parameters.get (pMod) * 0.01f;
        t.width01 = parameters.get (pWidth) * 0.01f;
        t.lowCutHz = parameters.get (pLowCut);
        t.highCutHz = parameters.get (pHighCut);
        t.drive01 = parameters.get (pDrive) * 0.01f;
        t.diffusion01 = parameters.get (pDiffusion) * 0.01f;
        t.freeze = parameters.get (pFreeze) >= 0.5f;
        t.lofi01 = parameters.get (pLofi) * 0.01f;
        t.shiftSemitones = std::round (parameters.get (pShift));
        return t;
    }

    FrameParameters DelayProcessor::frameParameters() const noexcept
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

    void DelayProcessor::prepare (const ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0 ? spec.sampleRate : 48000.0;
        visual.sampleRate.store (sampleRate, std::memory_order_relaxed);
        for (int i = 0; i < numAlgorithms; ++i)
            engines[(size_t) i]->prepare (sampleRate, modSeed + (std::uint64_t) i * 7919u);
        algorithmFade.prepare (sampleRate, 60.0f);
        frame.prepare (sampleRate);
        // Echo tails ring on after the input stops: auto gain only measures while the
        // input is playing, and never lifts the level by more than 6 dB.
        frame.getAutoGain().setInputGate (true);
        frame.getAutoGain().setMaxBoostDb (6.0f);
        duckAttack = (float) (1.0 - std::exp (-1.0 / (0.003 * sampleRate)));
        duckSmoothCoeff = (float) (1.0 - std::exp (-(double) controlInterval / (0.05 * sampleRate)));
        msMid.prepare (sampleRate, 30.0f);
        msSide.prepare (sampleRate, 30.0f);
        prepared = true;
        reset();
    }

    void DelayProcessor::reset() noexcept
    {
        if (! prepared) return;
        for (auto& e : engines) e->reset();
        activeEngine = std::clamp ((int) parameters.get (pAlgorithm), 0, numAlgorithms - 1);
        fadingEngine = -1;
        algorithmFade.reset (1.0f);
        frame.reset (frameParameters());
        frame.getAutoGain().setInputGate (true);
        duckEnv = 0.0f;
        duckGainNow = duckGainTarget = 1.0f;
        duckAmount = parameters.get (pDuck) * 0.01f;
        controlPhase = 0;
        const int ms = (int) parameters.get (pMsMode);
        msMid.reset (ms == 1 ? 1.0f : 0.0f);
        msSide.reset (ms == 2 ? 1.0f : 0.0f);
        TransportInfo last;
        last.bpm = lastBpm;
        const auto t = readTargets (last);
        for (auto& e : engines) e->activate (t);
    }

    double DelayProcessor::getTailSeconds() const noexcept
    {
        if (parameters.get (pFreeze) >= 0.5f) return std::numeric_limits<double>::infinity();
        const double time = effectiveTimeMs (parameters.get (pTime), false, 0, 0.0) * 0.001
                          + std::abs (parameters.get (pOffset)) * 0.001;
        const double longest = std::max (time, (double) lastTimeMs * 0.001 + std::abs (parameters.get (pOffset)) * 0.001);
        const double extra = parameters.get (pAlgorithm) >= 1.5f ? 0.3 : 0.05;   // diffusers ring a little
        const double g = parameters.get (pFeedback) * 0.01 * maxLoopGain;
        if (g < 0.001) return longest + extra;
        // Time for the repeats to decay by 80 dB (the loop filters only make it shorter).
        return std::min (maxTailSeconds, longest * (1.0 + std::log (1.0e-4) / std::log (g)) + extra);
    }

    void DelayProcessor::process (float* const* channels, int numChannels, int numSamples,
                                  const TransportInfo& transport) noexcept
    {
        if (! prepared || numSamples <= 0 || numChannels <= 0 || channels == nullptr) return;
        ScopedFlushDenormals noDenormals;

        // --- read parameters (once per block) ---------------------------------------
        const int algo = std::clamp ((int) parameters.get (pAlgorithm), 0, numAlgorithms - 1);
        const auto t = readTargets (transport);
        lastTimeMs = t.timeMs;
        lastBpm = transport.bpm;
        frame.setTargets (frameParameters());
        const float duck01 = parameters.get (pDuck) * 0.01f;
        const int msMode = std::clamp ((int) parameters.get (pMsMode), 0, 2);
        msMid.setTarget (msMode == 1 ? 1.0f : 0.0f);
        msSide.setTarget (msMode == 2 ? 1.0f : 0.0f);
        duckRelease = (float) (1.0 - std::exp (-1.0 / (parameters.get (pDuckRelease) * 0.001 * sampleRate)));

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
        float inputPeak = 0.0f;

        // Control blocks sit on a fixed grid of `controlInterval` samples that carries on
        // across host blocks, so the result does not depend on the host's block size.
        for (int start = 0; start < numSamples;)
        {
            const int n = std::min (controlInterval - controlPhase, numSamples - start);
            const bool gridStart = controlPhase == 0;
            if (gridStart)
            {
                active.control (controlInterval);
                if (fading != nullptr) fading->control (controlInterval);
                frame.beginControlBlock (controlInterval);

                // Ducking: up to -24 dB on the repeats, depending on how loud the input is
                // (none below -40 dBFS, full from -10 dBFS). 0 % = exactly no change.
                duckAmount += (duck01 - duckAmount) * duckSmoothCoeff;
                if (std::abs (duck01 - duckAmount) < 1.0e-4f) duckAmount = duck01;
                if (duckAmount > 0.0f)
                {
                    const float envDb = gainToDb (std::max (duckEnv, 1.0e-6f));
                    duckGainTarget = dbToGain (-24.0f * duckAmount * std::clamp ((envDb + 40.0f) / 30.0f, 0.0f, 1.0f));
                }
                else duckGainTarget = 1.0f;
                duckStep = (duckGainTarget - duckGainNow) / (float) controlInterval;
            }

            for (int i = start; i < start + n; ++i)
            {
                const auto s = frame.input (left[i], right != nullptr ? right[i] : left[i]);
                const float level = std::max (std::abs (s.xL), std::abs (s.xR));
                inputPeak = std::max (inputPeak, level);
                duckEnv += (level > duckEnv ? duckAttack : duckRelease) * (level - duckEnv);
                duckEnv = flushDenormal (duckEnv);

                // M/S: what goes into the delay (Stereo leaves it exactly as it is)
                float inL = s.wetL, inR = s.wetR;
                const float mm = msMid.next(), ss = msSide.next();
                if (mm != 0.0f || ss != 0.0f)
                {
                    const float mid = 0.5f * (inL + inR), side = 0.5f * (inL - inR), keep = 1.0f - mm - ss;
                    inL = keep * inL + mm * mid + ss * side;
                    inR = keep * inR + mm * mid - ss * side;
                }

                float wetL = 0.0f, wetR = 0.0f;
                if (fading == nullptr) active.processSample (inL, inR, wetL, wetR);
                else
                {
                    const float x = algorithmFade.next();
                    active.processSample (inL, inR, wetL, wetR, x);
                    float fl = 0.0f, fr = 0.0f;
                    fading->processSample (inL, inR, fl, fr, 1.0f - x);
                    const float gIn = std::sin (x * pi * 0.5f), gOut = std::cos (x * pi * 0.5f);
                    wetL = wetL * gIn + fl * gOut;
                    wetR = wetR * gIn + fr * gOut;
                }
                for (int e = 0; e < numAlgorithms; ++e)
                    if (e != activeEngine && e != fadingEngine)
                        engines[(size_t) e]->prime (inL, inR);

                duckGainNow = i - start + controlPhase == controlInterval - 1 ? duckGainTarget : duckGainNow + duckStep;
                float oL = 0.0f, oR = 0.0f;
                frame.output (s, wetL, wetR, oL, oR, duckGainNow);
                if (right != nullptr) { left[i] = oL; right[i] = oR; }
                else                  { left[i] = 0.5f * (oL + oR); }
            }

            start += n;
            controlPhase = (controlPhase + n) % controlInterval;
            if (controlPhase != 0) continue;   // the host block ended inside a control block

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

        publishVisuals (inputPeak, parameters.get (pSync) >= 0.5f && transport.bpm > 1.0);
    }

    void DelayProcessor::publishVisuals (float inputPeak, bool synced) noexcept
    {
        const Engine& e = *engines[(size_t) activeEngine];
        constexpr auto relaxed = std::memory_order_relaxed;

        frame.publish (visual);
        visual.algorithm.store (activeEngine, relaxed);
        visual.timeMsL.store (e.currentTimeMs (0), relaxed);
        visual.timeMsR.store (e.currentTimeMs (1), relaxed);
        const float fz = e.freeze.getCurrent(), fb = e.feedback.getCurrent();
        visual.loopGain.store (fb + (1.0f - fb) * fz, relaxed);
        visual.toneTilt.store (e.toneSm.getCurrent(), relaxed);
        visual.stereo.store (e.stereo.getCurrent(), relaxed);
        visual.pingPong.store (e.pingPong.getCurrent(), relaxed);
        visual.freeze.store (fz, relaxed);
        visual.blur.store (e.cfg.diffuser ? e.diffGain / maxDiffuserGain : 0.0f, relaxed);
        visual.modulation.store (e.mod.getCurrent(), relaxed);
        visual.duckGain.store (duckGainNow, relaxed);
        visual.inputLevel.store (inputPeak, relaxed);
        visual.synced.store (synced, relaxed);
        visual.lofi.store (e.lofiSm.getCurrent(), relaxed);
        visual.shiftSemitones.store (e.shiftAmount.getCurrent() > 0.0f ? e.shiftSemis.getCurrent() : 0.0f, relaxed);
        visual.msMode.store (std::clamp ((int) parameters.get (pMsMode), 0, 2), relaxed);
        visual.blockCounter.fetch_add (1, relaxed);
    }
}
