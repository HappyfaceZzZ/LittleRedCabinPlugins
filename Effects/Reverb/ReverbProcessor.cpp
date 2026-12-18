#include "ReverbProcessor.h"
#include <limits>

namespace lrc::reverb
{
    using namespace lrc::dsp;

    namespace
    {
        constexpr int controlInterval = 16;
        constexpr int numLines = 8;
        constexpr int maxDiffusers = 6;
        constexpr int bloomTaps = 10;

        // Core delay lengths at Size scale 1 (ms): mutually prime-ish, a 3:1 spread
        constexpr float lineMs[numLines] { 29.7f, 37.1f, 41.9f, 47.3f, 53.9f, 61.1f, 67.7f, 79.3f };
        // Slow modulation rates of the lines (Hz), all different
        constexpr float lineLfoHz[numLines] { 0.13f, 0.21f, 0.17f, 0.29f, 0.11f, 0.23f, 0.31f, 0.19f };
        // Cloud: an allpass inside every core line (ms at scale 1), so the haze thickens on every pass
        constexpr float loopAllpassMs[numLines] { 3.1f, 4.3f, 5.9f, 7.1f, 8.3f, 9.7f, 11.3f, 12.7f };
        // Input diffusers (ms at scale 1), left and right slightly different
        constexpr float diffuserMs[2][maxDiffusers] { { 4.77f, 3.59f, 12.73f, 9.31f, 17.1f, 23.3f },
                                                      { 5.11f, 3.83f, 11.97f, 8.89f, 16.3f, 24.7f } };
        // Where each channel enters the core, and how the outputs read it: rows of an 8 x 8
        // Hadamard matrix, orthogonal to each other and to the all-ones vector.
        constexpr float injectL[numLines] { 1, 0, -1, 0, 1, 0, -1, 0 };
        constexpr float injectR[numLines] { 0, 1, 0, 1, 0, -1, 0, -1 };
        constexpr float readL[numLines]   { 1, -1, 1, -1, 1, -1, 1, -1 };
        constexpr float readR[numLines]   { 1, 1, -1, -1, 1, 1, -1, -1 };

        constexpr float minSizeScale = 0.35f, maxSizeScale = 2.2f;
        constexpr float maxPreDelayMs = 250.0f;
        constexpr float maxBloomSeconds = 2.5f;
        constexpr float maxEchoSeconds = 1.25f;
        constexpr float outputScale = 0.42f;
        constexpr float governorLimit = 0.35f;     // mean energy per line the loop may reach

        float sizeScale (float size01) noexcept
        {
            return minSizeScale * std::pow (maxSizeScale / minSizeScale, std::clamp (size01, 0.0f, 1.0f));
        }

        // Per-mode shape of the core (data, not code paths)
        struct ModeConfig
        {
            float sizeMultiplier;   // on the core lengths
            float modDepthMs;       // modulation depth of the core lines
            int   diffusers;        // input allpass stages
            float diffusion;        // their gain
            float diffuserScale;    // on their lengths
        };

        constexpr ModeConfig modeConfigs[numModes] {
            { 1.00f, 0.35f, 4, 0.62f, 1.0f },   // Shimmer
            { 1.10f, 0.40f, 4, 0.65f, 1.2f },   // Bloom
            { 1.35f, 1.00f, 6, 0.70f, 1.0f },   // Cloud (Aurora deepens the haze further)
            { 1.00f, 0.45f, 4, 0.62f, 1.0f },   // Chorale
            { 0.90f, 0.35f, 4, 0.60f, 1.0f },   // Swell
            { 0.85f, 0.40f, 4, 0.60f, 1.0f },   // Echo
        };

        // Vowel formants (Hz) and their levels: oo, oh, ah
        struct Vowel { float f[3], gain[3]; };
        constexpr Vowel vowels[3] {
            { { 300.0f, 870.0f, 2240.0f }, { 1.0f, 0.45f, 0.20f } },
            { { 450.0f, 800.0f, 2830.0f }, { 1.0f, 0.60f, 0.25f } },
            { { 730.0f, 1090.0f, 2440.0f }, { 1.0f, 0.70f, 0.30f } },
        };
        constexpr float formantQ[3] { 7.0f, 9.0f, 11.0f };

        float smoothingCoeff (double sr, float seconds) noexcept
        {
            return (float) (1.0 - std::exp (-(double) controlInterval / (std::max (1.0e-3, (double) seconds) * sr)));
        }

        // Pitch shifter: two read heads sweeping a short window, crossfaded (sin^2).
        struct PitchShifter
        {
            float phase = 0.0f;
            float read (const DelayLine& line, float windowSamples) const noexcept
            {
                const float p2 = phase + 0.5f >= 1.0f ? phase - 0.5f : phase + 0.5f;
                const float w1 = std::sin (pi * phase), w2 = std::sin (pi * p2);
                return w1 * w1 * line.read (2.0f + windowSamples * (1.0f - phase))
                     + w2 * w2 * line.read (2.0f + windowSamples * (1.0f - p2));
            }
            void advance (float ratio, float windowSamples) noexcept
            {
                phase += (ratio - 1.0f) / windowSamples;
                if (phase >= 1.0f) phase -= 1.0f;
            }
        };
    }

    DecayBands decayBands (float air) noexcept
    {
        air = std::clamp (air, -1.0f, 1.0f);
        // Neutral: the top rings a little over half as long as the low end, as in a real hall.
        // Air right: the top rings as long as Decay and the low end gets lighter; left: warm.
        if (air >= 0.0f) return { 1.0f - 0.35f * air, 0.55f + 0.45f * air };
        return { 1.0f - 0.25f * air, 0.55f + 0.33f * air };
    }

    const EffectDescriptor ReverbProcessor::descriptor { "lrc.reverb", "Norrsken", 1 };

    // =====================================================================================
    // One engine: the core plus the pre-stage and post-stage of one mode
    // =====================================================================================
    struct ReverbProcessor::Engine
    {
        Mode mode = Mode::shimmer;
        double sr = 48000.0;
        std::uint64_t seed = 1;

        // Input
        OnePole lowCut[2][2];
        DelayLine preDelay[2];
        float preDelaySamples = 0.0f;

        // Bloom
        DelayLine bloomLine[2];
        float bloomSeconds = 1.0f, bloomJitter[bloomTaps] {}, bloomGain[bloomTaps] {};

        // Swell (the swelled signal runs 3 ms behind the onset detector, so the fade-in
        // has already restarted when the attack arrives)
        DelayLine swellDelay[2];
        float envFast = 0.0f, envSlow = 0.0f, swell = 1.0f, swellSeconds = 1.0f;
        bool swellDip = false;
        int holdoff = 0;
        float fastAttack = 0, fastRelease = 0, slowCoeff = 0;

        // Echo
        DelayLine echoLine[2];
        OnePole echoLow[2], echoHigh[2];
        Drift echoWow;
        Lfo echoFlutter;
        float echoLoop[2] {}, echoBase = 0.3f;

        // Diffusion
        DelayLine diffuser[2][maxDiffusers];
        float diffuserLen[2][maxDiffusers] {};
        Drift diffuserDrift[2];

        // Core
        DelayLine line[numLines], loopAllpass[numLines];
        float loopAllpassLen[numLines] {}, loopAllpassGain = 0.0f;
        OnePole damping[numLines];
        Lfo lfo[numLines];
        Drift drift[numLines];
        float len[numLines] {}, lenStep[numLines] {};
        float gLow[numLines] {}, gHigh[numLines] {}, gLowStep[numLines] {}, gHighStep[numLines] {};
        float modDepth = 0.0f;
        float governor = 1.0f, energy = 0.0f, freezeReference = 0.0f;

        // Shimmer
        DelayLine pitchLine[2];
        PitchShifter octave[2], fifth[2];
        OnePole shimmerLow[2], shimmerHigh1[2], shimmerHigh2[2];
        float shimmerOut[2] {}, shimmerGain = 0.0f, fifthGain = 0.0f, pitchWindow = 2400.0f;

        // Chorale
        StateVariableFilter formant[2][3];
        Drift vowelDrift;
        float vowel = 0.0f, choir = 0.0f, formantGain[3] {};

        // Smoothed controls (control rate)
        float size = 0.6f, glow = 0.5f, air = 0.2f, logDecay = std::log (4.5f), preDelayMs = 20.0f;
        float coeffSlow = 0, coeffMid = 0, coeffFast = 0;
        Ramp freezeRamp, inputRamp;   // inputRamp: 1 = taking input (0 while ringing out)
        float tailPeak = 0.0f;

        void prepare (double sampleRate, std::uint64_t s)
        {
            sr = sampleRate;
            seed = s;
            const auto samples = [this] (double seconds) { return (int) std::ceil (seconds * sr) + 16; };
            for (int c = 0; c < 2; ++c)
            {
                preDelay[c].prepare (samples (maxPreDelayMs * 0.001));
                bloomLine[c].prepare (samples (maxBloomSeconds * 1.08));
                echoLine[c].prepare (samples (maxEchoSeconds));
                pitchLine[c].prepare (samples (0.08));
                swellDelay[c].prepare (samples (0.01));
                for (int k = 0; k < maxDiffusers; ++k)
                    diffuser[c][k].prepare (samples (diffuserMs[c][k] * 0.001 * 3.2 * std::sqrt (maxSizeScale) + 0.004));
            }
            const float maxMul = 1.35f;
            for (int i = 0; i < numLines; ++i)
            {
                line[i].prepare (samples (lineMs[i] * 0.001 * maxSizeScale * maxMul + 0.004));
                loopAllpass[i].prepare (samples (loopAllpassMs[i] * 0.001 * std::sqrt (maxSizeScale) + 0.002));
            }

            pitchWindow = (float) (0.05 * sr);
            coeffSlow = smoothingCoeff (sr, 0.4f);
            coeffMid = smoothingCoeff (sr, 0.15f);
            coeffFast = smoothingCoeff (sr, 0.05f);
            fastAttack = (float) (1.0 - std::exp (-1.0 / (0.002 * sr)));
            fastRelease = (float) (1.0 - std::exp (-1.0 / (0.06 * sr)));
            slowCoeff = (float) (1.0 - std::exp (-1.0 / (0.25 * sr)));
            freezeRamp.prepare (sr, 80.0f);
            inputRamp.prepare (sr, 30.0f);

            Random rng (seed ^ 0xB10051ull);
            float sum = 0.0f;
            for (int k = 0; k < bloomTaps; ++k)
            {
                bloomJitter[k] = 1.0f + 0.12f * rng.nextBipolar();
                bloomGain[k] = std::pow ((float) (k + 1) / (float) bloomTaps, 1.5f);
                sum += bloomGain[k] * bloomGain[k];
            }
            for (auto& gk : bloomGain) gk /= std::sqrt (sum);
            reset();
        }

        void setMode (Mode m) noexcept { mode = m; }

        // Bloom opens over 0.15 - 2.5 s; Cloud has a short bloom of its own (0.1 - 0.4 s),
        // so the haze fades in instead of starting with an attack
        float bloomTarget() const noexcept
        {
            return mode == Mode::cloud ? 0.1f + 0.3f * glow : 0.15f + (maxBloomSeconds - 0.15f) * std::pow (glow, 1.2f);
        }

        void reset() noexcept
        {
            for (int c = 0; c < 2; ++c)
            {
                for (auto& f : lowCut[c]) f.reset();
                preDelay[c].reset();
                // Only the lines this mode uses are cleared (the big ones cost time)
                if (mode == Mode::bloom || mode == Mode::cloud) bloomLine[c].reset();
                if (mode == Mode::echo) echoLine[c].reset();
                if (mode == Mode::shimmer) pitchLine[c].reset();
                swellDelay[c].reset();
                for (auto& d : diffuser[c]) d.reset();
                echoLow[c].reset(); echoHigh[c].reset();
                shimmerLow[c].reset(); shimmerHigh1[c].reset(); shimmerHigh2[c].reset();
                for (auto& f : formant[c]) f.reset();
                echoLoop[c] = shimmerOut[c] = 0.0f;
                octave[c].phase = c == 0 ? 0.0f : 0.25f;
                fifth[c].phase = c == 0 ? 0.6f : 0.85f;
                diffuserDrift[c].prepare (sr, seed + 11u + (std::uint64_t) c);
            }
            for (int i = 0; i < numLines; ++i)
            {
                line[i].reset();
                loopAllpass[i].reset();
                damping[i].reset();
                lfo[i].prepare (sr);
                lfo[i].setPhase ((double) i / numLines);
                drift[i].prepare (sr, seed + 101u + (std::uint64_t) i);
            }
            echoWow.prepare (sr, seed + 7u);
            echoFlutter.prepare (sr);
            vowelDrift.prepare (sr, seed + 3u);
            envFast = envSlow = 0.0f;
            swell = 0.0f; swellDip = false; holdoff = 0;
            governor = 1.0f; energy = 0.0f; freezeReference = 0.0f;
            tailPeak = 0.0f;
            inputRamp.reset (1.0f);
        }

        // Jumps every smoothed control to its target (prepare / a new engine)
        void snap (const Targets& t) noexcept
        {
            size = t.size01; glow = t.glow01; air = t.air;
            logDecay = std::log (t.decaySeconds);
            preDelayMs = t.preDelayMs;
            freezeRamp.reset (t.freeze);
            bloomSeconds = bloomTarget();
            swellSeconds = 0.1f + 2.4f * std::pow (glow, 1.3f);
            echoBase = 0.11f + 0.32f * size;
            control (t, true);
            for (int i = 0; i < numLines; ++i)
            {
                len[i] += lenStep[i] * controlInterval; lenStep[i] = 0.0f;
                gLow[i] += gLowStep[i] * controlInterval; gLowStep[i] = 0.0f;
                gHigh[i] += gHighStep[i] * controlInterval; gHighStep[i] = 0.0f;
            }
        }

        void control (const Targets& t, bool immediate) noexcept
        {
            const auto glide = [immediate] (float& v, float target, float coeff)
            {
                v = immediate ? target : v + (target - v) * coeff;
            };
            glide (size, t.size01, coeffSlow);
            glide (glow, t.glow01, coeffMid);
            glide (air, t.air, coeffMid);
            glide (logDecay, std::log (std::clamp (t.decaySeconds, minDecaySeconds, maxDecaySeconds)), coeffMid);
            glide (preDelayMs, std::clamp (t.preDelayMs, 0.0f, maxPreDelayMs), coeffMid);
            freezeRamp.setTarget (t.freeze >= 0.5f ? 1.0f : 0.0f);

            const auto& cfg = modeConfigs[(int) mode];
            const float hz = std::clamp (t.lowCutHz, 20.0f, 1000.0f);
            for (int c = 0; c < 2; ++c) for (auto& f : lowCut[c]) f.setCutoff (sr, hz);
            preDelaySamples = (float) (preDelayMs * 0.001 * sr);

            // Core lengths, decay gains (two bands) and modulation
            const float scale = sizeScale (size) * cfg.sizeMultiplier;
            const float decay = std::exp (logDecay);
            const auto bands = decayBands (air);
            const float f = freezeRamp.getCurrent();
            for (int i = 0; i < numLines; ++i)
            {
                const float target = (float) (lineMs[i] * 0.001 * scale * sr);
                const float newLen = immediate ? target : len[i] + (target - len[i]) * coeffSlow;
                lenStep[i] = (newLen - len[i]) / controlInterval;
                const float seconds = newLen / (float) sr;
                float gl = std::pow (10.0f, -3.0f * seconds / (decay * bands.lowMultiplier));
                float gh = std::pow (10.0f, -3.0f * seconds / (decay * bands.highMultiplier));
                gl += (1.0f - gl) * f;
                gh += (1.0f - gh) * f;
                gLowStep[i] = (gl - gLow[i]) / controlInterval;
                gHighStep[i] = (gh - gHigh[i]) / controlInterval;
                damping[i].setCutoff (sr, dampingCrossoverHz);
                drift[i].advance (mode == Mode::cloud ? 0.6f : 0.35f, controlInterval);
            }
            loopAllpassGain = mode == Mode::cloud ? 0.5f + 0.2f * glow : 0.0f;
            for (int i = 0; i < numLines; ++i)
                loopAllpassLen[i] = (float) (loopAllpassMs[i] * 0.001 * std::sqrt (sizeScale (size)) * sr);
            const float depthMs = cfg.modDepthMs + (mode == Mode::cloud ? 2.0f * glow : 0.0f);
            modDepth = (float) (depthMs * 0.001 * sr);

            // Diffusers (Cloud: more, longer, and deeper with Aurora)
            const float dScale = cfg.diffuserScale * (mode == Mode::cloud ? 1.0f + 0.4f * glow : 1.0f) * std::sqrt (sizeScale (size));
            for (int c = 0; c < 2; ++c)
            {
                diffuserDrift[c].advance (0.2f, controlInterval);
                for (int k = 0; k < maxDiffusers; ++k)
                    diffuserLen[c][k] = (float) (diffuserMs[c][k] * 0.001 * dScale * sr);
            }

            // Mode controls
            switch (mode)
            {
                case Mode::shimmer:
                    // The climb: octave up, plus a fifth above that from 60 % Aurora. Freeze keeps
                    // it moving, more gently.
                    shimmerGain = 0.5f * glow * (1.0f - 0.4f * f);
                    fifthGain = std::clamp ((glow - 0.6f) / 0.4f, 0.0f, 1.0f) * 0.45f;
                    break;
                case Mode::bloom:
                case Mode::cloud:
                    glide (bloomSeconds, bloomTarget(), coeffSlow);
                    break;
                case Mode::chorale:
                {
                    vowelDrift.advance (0.08f, controlInterval);
                    vowel = std::clamp (0.3f + 1.3f * glow + 0.5f * vowelDrift.getCurrent(), 0.0f, 2.0f);
                    choir = 0.35f + 0.6f * glow;
                    const int a = std::min (1, (int) vowel);
                    const float w = vowel - (float) a;
                    for (int j = 0; j < 3; ++j)
                    {
                        const float fhz = vowels[a].f[j] + (vowels[a + 1].f[j] - vowels[a].f[j]) * w;
                        formantGain[j] = (vowels[a].gain[j] + (vowels[a + 1].gain[j] - vowels[a].gain[j]) * w) / formantQ[j];
                        for (int c = 0; c < 2; ++c) formant[c][j].setCutoff (sr, fhz * (c == 0 ? 1.0f : 1.015f), formantQ[j]);
                    }
                    break;
                }
                case Mode::swell:
                    swellSeconds = 0.1f + 2.4f * std::pow (glow, 1.3f);
                    break;
                case Mode::echo:
                    glide (echoBase, 0.11f + 0.32f * size, coeffSlow);
                    for (int c = 0; c < 2; ++c)
                    {
                        echoLow[c].setCutoff (sr, 4200.0f);
                        echoHigh[c].setCutoff (sr, 150.0f);
                    }
                    echoWow.advance (0.6f, controlInterval);
                    break;
                default: break;
            }
            for (int c = 0; c < 2; ++c)
            {
                shimmerLow[c].setCutoff (sr, 300.0f);
                shimmerHigh1[c].setCutoff (sr, 7000.0f);
                shimmerHigh2[c].setCutoff (sr, 7000.0f);
            }

            // Loop governor: the mean energy per line stays under a limit; frozen, it holds
            // the level the tail had when Freeze came on.
            float limit = governorLimit;
            if (f > 0.0f)
            {
                if (freezeRamp.isActive() || freezeReference <= 0.0f) freezeReference = std::max (freezeReference, energy);
                limit = std::min (limit, std::max (freezeReference, 1.0e-6f));
            }
            else freezeReference = 0.0f;
            const float target = energy > limit ? std::sqrt (limit / energy) : 1.0f;
            governor += (target - governor) * (target < governor ? 0.3f : 0.05f);
        }

        // Swell: an onset restarts the fade-in (a short dip first, so nothing clicks)
        float swellGain (float level) noexcept
        {
            envFast += (level > envFast ? fastAttack : fastRelease) * (level - envFast);
            envSlow += slowCoeff * (envFast - envSlow);
            if (holdoff > 0) --holdoff;
            // In silence the fade-in waits at zero (nothing sounds, so nothing clicks)
            if (envFast < 0.002f && ! swellDip) swell = 0.0f;
            if (holdoff == 0 && envFast > 0.003f && envFast > 2.0f * envSlow + 1.0e-4f)
            {
                swellDip = true;
                holdoff = (int) (0.12 * sr);
            }
            if (swellDip)
            {
                swell -= 1.0f / (float) (0.0025 * sr);
                if (swell <= 0.0f) { swell = 0.0f; swellDip = false; }
            }
            else swell = std::min (1.0f, swell + 1.0f / (swellSeconds * (float) sr));
            const float s = std::sin (0.5f * pi * swell);
            return s * s;
        }

        void processSample (float xL, float xR, float& outL, float& outR) noexcept
        {
            const float in = inputRamp.next();
            const float frz = freezeRamp.next();
            const float take = in * (1.0f - frz);
            const auto& cfg = modeConfigs[(int) mode];

            float x[2] { xL * take, xR * take };
            float direct[2] { 0.0f, 0.0f };

            if (mode == Mode::swell)
            {
                const float g = swellGain (std::max (std::abs (xL), std::abs (xR)));
                const float lag = (float) (0.003 * sr);
                for (int c = 0; c < 2; ++c)
                {
                    swellDelay[c].push (x[c]);
                    x[c] = g * swellDelay[c].read (lag);
                }
                direct[0] = 0.9f * x[0];
                direct[1] = 0.9f * x[1];
            }

            // Low cut and pre-delay
            float pre[2];
            for (int c = 0; c < 2; ++c)
            {
                const float h = lowCut[c][1].highpass (lowCut[c][0].highpass (x[c]));
                preDelay[c].push (h);
                pre[c] = preDelaySamples < 1.0f ? h : preDelay[c].read (preDelaySamples);
            }

            // Mode pre-stage
            float echoes[2] { 0.0f, 0.0f };
            if (mode == Mode::bloom || mode == Mode::cloud)
            {
                const float t = bloomSeconds * (float) sr;
                for (int c = 0; c < 2; ++c)
                {
                    bloomLine[c].push (pre[c]);
                    float sum = 0.0f;
                    for (int k = 0; k < bloomTaps; ++k)
                    {
                        const float jitter = c == 0 ? bloomJitter[k] : bloomJitter[bloomTaps - 1 - k];
                        sum += bloomGain[k] * bloomLine[c].read (t * std::min (1.07f, (float) (k + 1) / bloomTaps * jitter));
                    }
                    pre[c] = sum;
                }
            }
            else if (mode == Mode::echo)
            {
                const float wow = 1.0f + 0.0025f * echoWow.getCurrent() + 0.0003f * echoFlutter.value (LfoShape::sine);
                echoFlutter.advance (3.1f);
                const float base = echoBase * (float) sr * wow;
                const float feedback = 0.15f + 0.55f * glow;
                float head[2][3];
                for (int c = 0; c < 2; ++c)
                {
                    const float rec = pre[c] + feedback * softClip (echoLoop[c]);
                    echoLine[c].push (echoLow[c].lowpass (echoHigh[c].highpass (rec)));
                    head[c][0] = echoLine[c].read (base);
                    head[c][1] = echoLine[c].read (base * 1.62f);
                    head[c][2] = echoLine[c].read (base * 2.35f);
                }
                // The middle head crosses sides: the repeats move across the stereo field
                echoes[0] = 0.55f * head[0][0] + 0.4f * head[1][1] + 0.3f * head[0][2];
                echoes[1] = 0.55f * head[1][0] + 0.4f * head[0][1] + 0.3f * head[1][2];
                for (int c = 0; c < 2; ++c)
                {
                    echoLoop[c] = echoes[c];
                    pre[c] = 0.35f * pre[c] + 0.8f * echoes[c];
                }
            }

            // Diffusion (allpass chain); Cloud's lengths drift
            const int stages = cfg.diffusers;
            const float g = mode == Mode::cloud ? std::min (0.78f, cfg.diffusion + 0.08f * glow) : cfg.diffusion;
            for (int c = 0; c < 2; ++c)
            {
                float v = pre[c];
                const float wobble = mode == Mode::cloud ? 0.0015f * (float) sr * diffuserDrift[c].getCurrent() : 0.0f;
                for (int k = 0; k < stages; ++k)
                {
                    const float d = diffuserLen[c][k] + (k >= 4 ? wobble : 0.0f);
                    const float delayed = diffuser[c][k].read (std::max (1.0f, d));
                    const float w = v + g * delayed;
                    diffuser[c][k].push (flushDenormal (w));
                    v = delayed - g * w;
                }
                pre[c] = v;
            }

            // Shimmer feeds the climbing octaves back into the core
            if (mode == Mode::shimmer)
            {
                pre[0] += shimmerGain * shimmerOut[1];
                pre[1] += shimmerGain * shimmerOut[0];
            }

            // Core
            float y[numLines], v[numLines], sum = 0.0f, e = 0.0f;
            for (int i = 0; i < numLines; ++i)
            {
                len[i] += lenStep[i];
                gLow[i] += gLowStep[i];
                gHigh[i] += gHighStep[i];
                lfo[i].advance (lineLfoHz[i]);
                const float mod = modDepth * (0.5f + 0.5f * (0.5f * lfo[i].value (LfoShape::sine) + 0.5f * drift[i].getCurrent()));
                y[i] = line[i].read (len[i] + mod);
                const float lo = damping[i].lowpass (y[i]);
                v[i] = governor * (gLow[i] * lo + gHigh[i] * (y[i] - lo));
                if (loopAllpassGain > 0.0f)
                {
                    const float delayed = loopAllpass[i].read (loopAllpassLen[i]);
                    const float w = v[i] + loopAllpassGain * delayed;
                    loopAllpass[i].push (flushDenormal (w));
                    v[i] = delayed - loopAllpassGain * w;
                }
                sum += v[i];
                e += y[i] * y[i];
            }
            energy = e / numLines;
            const float house = sum * (2.0f / numLines);
            float tail[2] { 0.0f, 0.0f };
            for (int i = 0; i < numLines; ++i)
            {
                const float f = v[i] - house + 0.5f * (injectL[i] * pre[0] + injectR[i] * pre[1]);
                line[i].push (flushDenormal (std::clamp (f, -8.0f, 8.0f)));
                tail[0] += readL[i] * y[i];
                tail[1] += readR[i] * y[i];
            }
            tail[0] *= outputScale;
            tail[1] *= outputScale;

            if (mode == Mode::shimmer)
            {
                const float ratioFifth = 1.5f * 2.0f;   // a fifth above the octave
                for (int c = 0; c < 2; ++c)
                {
                    pitchLine[c].push (shimmerLow[c].highpass (tail[c]));
                    float s = octave[c].read (pitchLine[c], pitchWindow);
                    if (fifthGain > 0.0f) s += fifthGain * fifth[c].read (pitchLine[c], pitchWindow * 0.5f);
                    octave[c].advance (2.0f, pitchWindow);
                    fifth[c].advance (ratioFifth, pitchWindow * 0.5f);
                    shimmerOut[c] = shimmerHigh2[c].lowpass (shimmerHigh1[c].lowpass (s));
                }
            }
            else if (mode == Mode::chorale)
            {
                for (int c = 0; c < 2; ++c)
                {
                    float sung = 0.0f;
                    for (int j = 0; j < 3; ++j) sung += formantGain[j] * formant[c][j].process (tail[c]).bp;
                    tail[c] = (1.0f - choir) * tail[c] + choir * 3.2f * sung;
                }
            }

            outL = tail[0] + direct[0] + 0.5f * echoes[0];
            outR = tail[1] + direct[1] + 0.5f * echoes[1];
            tailPeak = std::max ({ tailPeak, std::abs (outL), std::abs (outR) });
        }
    };

    // =====================================================================================

    ReverbProcessor::ReverbProcessor() : parameters (registry())
    {
        for (auto& e : engines) e = std::make_unique<Engine>();
    }

    ReverbProcessor::~ReverbProcessor() = default;

    ReverbProcessor::Targets ReverbProcessor::readTargets() const noexcept
    {
        Targets t;
        t.decaySeconds = parameters.get (pDecay);
        t.size01 = parameters.get (pSize) * 0.01f;
        t.glow01 = parameters.get (pGlow) * 0.01f;
        t.air = parameters.get (pAir) * 0.01f;
        t.preDelayMs = parameters.get (pPreDelay);
        t.lowCutHz = parameters.get (pLowCut);
        t.freeze = parameters.get (pFreeze) >= 0.5f ? 1.0f : 0.0f;
        return t;
    }

    FrameParameters ReverbProcessor::frameParameters() const noexcept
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

    double ReverbProcessor::getTailSeconds() const noexcept
    {
        if (parameters.get (pFreeze) >= 0.5f) return std::numeric_limits<double>::infinity();
        const auto mode = (Mode) std::clamp ((int) parameters.get (pMode), 0, numModes - 1);
        const double glow = parameters.get (pGlow) * 0.01;
        double extra = parameters.get (pPreDelay) * 0.001 + 0.2;
        if (mode == Mode::bloom) extra += maxBloomSeconds;
        if (mode == Mode::cloud) extra += 0.4;
        if (mode == Mode::echo) extra += 2.35 * (0.11 + 0.32 * parameters.get (pSize) * 0.01) * (1.0 + 6.0 * glow);
        // Shimmer's climb and the longest band (Air) ring past Decay
        const double longest = parameters.get (pDecay) * std::max (decayBands (parameters.get (pAir) * 0.01f).lowMultiplier, 1.0f);
        return std::min (maxTailSeconds, longest * 1.5 * (mode == Mode::shimmer ? 1.0 + glow : 1.0) + extra);
    }

    void ReverbProcessor::prepare (const ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0 ? spec.sampleRate : 48000.0;
        visual.sampleRate.store (sampleRate, std::memory_order_relaxed);
        engines[0]->prepare (sampleRate, modSeed);
        engines[1]->prepare (sampleRate, modSeed ^ 0x5A5A5A5Aull);
        modeFade.prepare (sampleRate, modeFadeSeconds * 1000.0f);
        frame.prepare (sampleRate);
        duckAttack = (float) (1.0 - std::exp (-1.0 / (0.003 * sampleRate)));
        duckRelease = (float) (1.0 - std::exp (-1.0 / (0.25 * sampleRate)));
        prepared = true;
        reset();
    }

    void ReverbProcessor::reset() noexcept
    {
        if (! prepared) return;
        active = 0;
        fading = hurried = false;
        modeFade.prepare (sampleRate, modeFadeSeconds * 1000.0f);
        modeFade.reset (0.0f);
        frame.reset (frameParameters());
        const auto t = readTargets();
        const auto mode = (Mode) std::clamp ((int) parameters.get (pMode), 0, numModes - 1);
        for (auto& e : engines)
        {
            e->setMode (mode);
            e->reset();
            e->snap (t);
        }
        engines[1]->inputRamp.reset (0.0f);
        duckEnv = 0.0f;
        duckGainNow = 1.0f;
        duckStep = 0.0f;
        controlPhase = 0;
    }

    void ReverbProcessor::process (float* const* channels, int numChannels, int numSamples, const TransportInfo&) noexcept
    {
        if (! prepared || numSamples <= 0 || numChannels <= 0 || channels == nullptr) return;
        ScopedFlushDenormals noDenormals;

        const auto mode = (Mode) std::clamp ((int) parameters.get (pMode), 0, numModes - 1);
        const auto t = readTargets();
        frame.setTargets (frameParameters());
        const float duck01 = parameters.get (pDuck) * 0.01f;

        // A new mode starts in the other engine; the old one stops taking input and rings
        // out under the fade. A further change during a fade first hurries the ringing
        // engine out (50 ms), then starts.
        if (mode != engines[(size_t) active]->mode && fading && ! hurried)
        {
            modeFade.prepare (sampleRate, 50.0f);
            hurried = true;
        }
        if (mode != engines[(size_t) active]->mode && ! fading)
        {
            modeFade.prepare (sampleRate, modeFadeSeconds * 1000.0f);
            hurried = false;
            const int next = 1 - active;
            auto& e = *engines[(size_t) next];
            e.setMode (mode);
            e.reset();
            e.snap (t);
            engines[(size_t) active]->inputRamp.setTarget (0.0f);
            active = next;
            fading = true;
            modeFade.reset (1.0f);
            modeFade.setTarget (0.0f);
        }

        Engine& a = *engines[(size_t) active];
        Engine* old = fading ? engines[(size_t) (1 - active)].get() : nullptr;
        a.tailPeak = 0.0f;

        float* left  = channels[0];
        float* right = numChannels > 1 ? channels[1] : nullptr;
        float inputPeak = 0.0f;

        for (int start = 0; start < numSamples;)
        {
            const int n = std::min (controlInterval - controlPhase, numSamples - start);
            if (controlPhase == 0)
            {
                a.control (t, false);
                if (old != nullptr) old->control (t, false);
                frame.beginControlBlock (controlInterval);

                // Ducking: up to -18 dB on the tail, depending on how loud the input is
                float target = 1.0f;
                if (duck01 > 0.0f)
                {
                    const float envDb = gainToDb (std::max (duckEnv, 1.0e-6f));
                    target = dbToGain (-18.0f * duck01 * std::clamp ((envDb + 40.0f) / 30.0f, 0.0f, 1.0f));
                }
                duckStep = (target - duckGainNow) / (float) controlInterval;
            }

            for (int i = start; i < start + n; ++i)
            {
                const auto s = frame.input (left[i], right != nullptr ? right[i] : left[i]);
                const float level = std::max (std::abs (s.xL), std::abs (s.xR));
                inputPeak = std::max (inputPeak, level);
                duckEnv += (level > duckEnv ? duckAttack : duckRelease) * (level - duckEnv);
                duckEnv = flushDenormal (duckEnv);

                float wetL = 0.0f, wetR = 0.0f;
                a.processSample (s.wetL, s.wetR, wetL, wetR);
                if (old != nullptr)
                {
                    const float x = modeFade.next();
                    float fl = 0.0f, fr = 0.0f;
                    old->processSample (s.wetL, s.wetR, fl, fr);
                    wetL += x * fl;
                    wetR += x * fr;
                }

                duckGainNow += duckStep;
                float oL = 0.0f, oR = 0.0f;
                frame.output (s, wetL, wetR, oL, oR, std::clamp (duckGainNow, 0.0f, 1.0f));
                if (right != nullptr) { left[i] = oL; right[i] = oR; }
                else                  { left[i] = 0.5f * (oL + oR); }
            }

            start += n;
            controlPhase = (controlPhase + n) % controlInterval;
            if (controlPhase != 0) continue;   // the host block ended inside a control block

            frame.endControlBlock();
            if (old != nullptr && ! modeFade.isActive())
            {
                fading = false;
                old = nullptr;
            }
        }

        for (int c = 2; c < numChannels; ++c)
            for (int i = 0; i < numSamples; ++i) channels[c][i] = 0.0f;

        publishVisuals (inputPeak, a.tailPeak);
    }

    void ReverbProcessor::publishVisuals (float inputPeak, float tailPeak) noexcept
    {
        const Engine& e = *engines[(size_t) active];
        constexpr auto relaxed = std::memory_order_relaxed;
        frame.publish (visual);
        visual.mode.store ((int) e.mode, relaxed);
        visual.decaySeconds.store (parameters.get (pDecay), relaxed);
        visual.size.store (parameters.get (pSize) * 0.01f, relaxed);
        visual.glow.store (parameters.get (pGlow) * 0.01f, relaxed);
        visual.air.store (parameters.get (pAir) * 0.01f, relaxed);
        visual.preDelayMs.store (parameters.get (pPreDelay), relaxed);
        visual.freeze.store (e.freezeRamp.getCurrent(), relaxed);
        visual.tailLevel.store (tailPeak, relaxed);
        visual.inputLevel.store (inputPeak, relaxed);
        visual.duckGain.store (duckGainNow, relaxed);
        visual.swellGain.store (e.mode == Mode::swell ? std::sin (0.5f * pi * e.swell) * std::sin (0.5f * pi * e.swell) : 1.0f, relaxed);
        visual.vowel.store (e.vowel, relaxed);
        visual.blockCounter.fetch_add (1, relaxed);
    }
}
