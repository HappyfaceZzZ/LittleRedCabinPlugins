#include "SaturatorProcessor.h"

namespace lrc::saturator
{
    using namespace lrc::dsp;

    namespace
    {
        constexpr int controlInterval = 16;
        constexpr float typeFadeMs = 30.0f;

        // ---------------------------------------------------------------------------------
        // Fixed (per type) filters: RBJ biquads, transposed direct form II
        // ---------------------------------------------------------------------------------
        struct Biquad
        {
            float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

            enum class Kind { none, lowpass, highpass, peak, lowShelf, highShelf };

            void set (Kind kind, double sr, double hz, double q, double db) noexcept
            {
                if (kind == Kind::none) { b0 = 1; b1 = b2 = a1 = a2 = 0; return; }
                hz = std::clamp (hz, 10.0, 0.45 * sr);
                const double w = 2.0 * 3.14159265358979323846 * hz / sr, c = std::cos (w), s = std::sin (w);
                const double A = std::pow (10.0, db / 40.0);
                double B0 = 1, B1 = 0, B2 = 0, A0 = 1, A1 = 0, A2 = 0;
                switch (kind)
                {
                    case Kind::lowpass:
                    {
                        const double al = s / (2.0 * q);
                        B0 = (1 - c) * 0.5; B1 = 1 - c; B2 = B0; A0 = 1 + al; A1 = -2 * c; A2 = 1 - al;
                        break;
                    }
                    case Kind::highpass:
                    {
                        const double al = s / (2.0 * q);
                        B0 = (1 + c) * 0.5; B1 = -(1 + c); B2 = B0; A0 = 1 + al; A1 = -2 * c; A2 = 1 - al;
                        break;
                    }
                    case Kind::peak:
                    {
                        const double al = s / (2.0 * q);
                        B0 = 1 + al * A; B1 = -2 * c; B2 = 1 - al * A; A0 = 1 + al / A; A1 = -2 * c; A2 = 1 - al / A;
                        break;
                    }
                    case Kind::lowShelf:
                    case Kind::highShelf:
                    {
                        // shelf slope S = q
                        const double al = s * 0.5 * std::sqrt ((A + 1.0 / A) * (1.0 / q - 1.0) + 2.0), r = 2.0 * std::sqrt (A) * al;
                        if (kind == Kind::lowShelf)
                        {
                            B0 = A * ((A + 1) - (A - 1) * c + r); B1 = 2 * A * ((A - 1) - (A + 1) * c); B2 = A * ((A + 1) - (A - 1) * c - r);
                            A0 = (A + 1) + (A - 1) * c + r;       A1 = -2 * ((A - 1) + (A + 1) * c);   A2 = (A + 1) + (A - 1) * c - r;
                        }
                        else
                        {
                            B0 = A * ((A + 1) + (A - 1) * c + r); B1 = -2 * A * ((A - 1) + (A + 1) * c); B2 = A * ((A + 1) + (A - 1) * c - r);
                            A0 = (A + 1) - (A - 1) * c + r;       A1 = 2 * ((A - 1) - (A + 1) * c);     A2 = (A + 1) - (A - 1) * c - r;
                        }
                        break;
                    }
                    case Kind::none:
                    default: break;
                }
                b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0);
                a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
            }
            void reset() noexcept { z1 = z2 = 0; }
            float process (float x) noexcept
            {
                const float y = b0 * x + z1;
                z1 = flushDenormal (b1 * x - a1 * y + z2);
                z2 = flushDenormal (b2 * x - a2 * y);
                return y;
            }
        };

        struct FilterSpec { Biquad::Kind kind; float hz, q, db; };
        constexpr int maxPre = 3, maxPost = 4;

        // Static description of a type (data, not code paths)
        struct TypeConfig
        {
            const char* name;
            float minDriveDb, maxDriveDb;   // gain into the curve at Drive 0 / 100 %
            float compensation;             // fraction of the drive (dB) taken off after the curve
            float trimDb;                   // fixed level trim after the curve
            float baseBias, biasRange;      // curve offset at Bias 0 %, and added at 100 %
            FilterSpec pre[maxPre];
            FilterSpec post[maxPost];
        };

        using K = Biquad::Kind;
        constexpr FilterSpec none { K::none, 0, 0, 0 };

        const TypeConfig configs[numTypes] {
            { "Tape",  -6.0f, 24.0f, 0.70f,  0.0f, 0.00f, 0.30f,
              { { K::highShelf, 3000.0f, 0.7f, 6.0f }, none, none },
              { { K::highShelf, 3000.0f, 0.7f, -6.0f }, { K::peak, 75.0f, 0.7f, 1.5f }, { K::lowpass, 16000.0f, 0.6f, 0 }, none } },
            { "Tube",  -6.0f, 24.0f, 0.70f,  0.0f, 0.22f, 0.45f,
              { none, none, none },
              { { K::highShelf, 8000.0f, 0.7f, -1.5f }, none, none, none } },
            { "Iron",  -6.0f, 24.0f, 0.70f,  0.0f, 0.00f, 0.30f,
              { { K::lowShelf, 120.0f, 0.7f, 9.0f }, none, none },
              { { K::lowShelf, 120.0f, 0.7f, -7.5f }, { K::highShelf, 9000.0f, 0.7f, -2.0f }, none, none } },
            { "Clip",  -3.0f, 24.0f, 0.70f,  0.0f, 0.00f, 0.30f,
              { none, none, none },
              { none, none, none, none } },
            { "Phone",  0.0f, 30.0f, 0.70f,  4.0f, 0.20f, 0.40f,
              { { K::highpass, 350.0f, 0.707f, 0 }, { K::lowpass, 3400.0f, 0.707f, 0 }, { K::peak, 1700.0f, 1.4f, 6.0f } },
              { { K::highpass, 300.0f, 0.707f, 0 }, { K::lowpass, 3600.0f, 0.707f, 0 }, none, none } },
            // the fuzz is flat out from the start: no drive compensation, a fixed trim
            { "Saw",   10.0f, 40.0f, 0.00f, -22.5f, 0.10f, 0.30f,
              { { K::highpass, 70.0f, 0.707f, 0 }, { K::peak, 1000.0f, 0.7f, 6.0f }, none },
              { { K::peak, 100.0f, 0.8f, 12.0f }, { K::peak, 500.0f, 0.9f, -8.0f }, { K::peak, 1400.0f, 1.0f, 10.0f },
                { K::lowpass, 6500.0f, 0.707f, 0 } } },
        };

        const TypeConfig& config (SatType t) noexcept { return configs[std::clamp ((int) t, 0, numTypes - 1)]; }

        // Hard-kneed but smooth clipping: x / (1 + x^6)^(1/6). Linear to about 0.8, flat
        // above about 1.2, with no corner (a corner would fold back as aliasing).
        float clip6 (float x) noexcept
        {
            const float x2 = x * x, x6 = x2 * x2 * x2;
            return x / std::cbrt (std::sqrt (1.0f + x6));
        }
        float clip6Slope (float x) noexcept
        {
            const float x2 = x * x, x6 = x2 * x2 * x2;
            return 1.0f / ((1.0f + x6) * std::cbrt (std::sqrt (1.0f + x6)));
        }

        // Saw: a biased soft stage, then hard clipping of its output
        float sawFirst (float x, float b) noexcept
        {
            const float tb = std::tanh (b);
            return (std::tanh (x + b) - tb) / (1.0f - tb * tb);
        }
        float sawSecond (float x) noexcept { return clip6 (3.0f * x); }

        // The curve with a raw offset b: f(x + b) - f(b), scaled to slope 1 at x = 0
        float shapeRaw (SatType t, float x, float b) noexcept
        {
            x = std::clamp (x, -64.0f, 64.0f);
            switch (t)
            {
                case SatType::tape:
                case SatType::tube:
                case SatType::iron:
                {
                    const float tb = std::tanh (b);
                    return (std::tanh (x + b) - tb) / (1.0f - tb * tb);
                }
                case SatType::clip:
                    return (clip6 (x + b) - clip6 (b)) / clip6Slope (b);
                case SatType::phone:
                {
                    // rational curve: grittier than tanh, never flat
                    auto f = [] (float v) { return v / (1.0f + std::abs (v)); };
                    const float s = 1.0f + std::abs (b);
                    return (f (x + b) - f (b)) * s * s;
                }
                case SatType::saw:
                    // two stages (the DSP filters between them, see sawFirst / sawSecond)
                    return sawSecond (sawFirst (x, b));
                default: return x;
            }
        }

        float typeBias (SatType t, float bias01) noexcept
        {
            const auto& c = config (t);
            return c.baseBias + c.biasRange * std::clamp (bias01, 0.0f, 1.0f);
        }

        // Envelope follower coefficient for a time constant
        float envCoeff (double sr, float ms) noexcept { return (float) (1.0 - std::exp (-1.0 / (0.001 * ms * sr))); }
    }

    float shapeSample (SatType t, float x, float bias01) noexcept { return shapeRaw (t, x, typeBias (t, bias01)); }

    float driveGain (SatType t, float drive01) noexcept
    {
        const auto& c = config (t);
        return dbToGain (c.minDriveDb + (c.maxDriveDb - c.minDriveDb) * std::clamp (drive01, 0.0f, 1.0f));
    }

    float compensationGain (SatType t, float drive01) noexcept
    {
        const auto& c = config (t);
        const float driveDb = c.minDriveDb + (c.maxDriveDb - c.minDriveDb) * std::clamp (drive01, 0.0f, 1.0f);
        return dbToGain (-c.compensation * driveDb + c.trimDb);
    }

    float transferCurve (SatType t, float drive01, float bias01, float x) noexcept
    {
        return compensationGain (t, drive01) * shapeSample (t, driveGain (t, drive01) * x, bias01);
    }

    const EffectDescriptor SaturatorProcessor::descriptor { "lrc.saturator", "Brasa", 1 };

    // ---------------------------------------------------------------------------------
    // One type's complete processing state (both channels)
    // ---------------------------------------------------------------------------------
    struct SaturatorProcessor::Engine
    {
        explicit Engine (SatType t) : type (t), cfg (config (t)) {}

        const SatType type;
        const TypeConfig& cfg;
        double sr = 48000.0;

        Biquad pre[2][maxPre], post[2][maxPost];
        Oversampler4x os[2];
        StateVariableFilter lowCut[2], highCut[2];
        OnePole toneSplit[2], dcBlock[2];
        OnePole sawInterstage[2];   // Saw: low-pass between the two clipping stages (at 4x)
        Smoother drive, comp, toneLow, toneHigh, dyn, bias, lowAmount, highAmount, lowLog, highLog;
        float envFast = 0, envSlow = 0, sag = 0, dynGain = 1;
        float fastAttack = 0, fastRelease = 0, slowAttack = 0, slowRelease = 0, sagAttack = 0, sagRelease = 0;

        void prepare (double sampleRate)
        {
            sr = sampleRate;
            for (int ch = 0; ch < 2; ++ch)
            {
                for (int i = 0; i < maxPre; ++i)
                    pre[ch][i].set (cfg.pre[i].kind, sr, cfg.pre[i].hz, cfg.pre[i].q, cfg.pre[i].db);
                for (int i = 0; i < maxPost; ++i)
                    post[ch][i].set (cfg.post[i].kind, sr, cfg.post[i].hz, cfg.post[i].q, cfg.post[i].db);
                toneSplit[ch].setCutoff (sr, 1000.0f);
                sawInterstage[ch].setCutoff (sr * Oversampler4x::factor, 5000.0f);
                dcBlock[ch].setCutoff (sr, 5.0f);
            }
            for (auto* s : { &drive, &comp, &toneLow, &toneHigh, &bias, &lowAmount, &highAmount }) s->prepare (sr, 40.0f);
            dyn.prepare (sr, 60.0f);
            lowLog.prepare (sr, 60.0f);
            highLog.prepare (sr, 60.0f);
            fastAttack = envCoeff (sr, 0.5f);
            fastRelease = envCoeff (sr, 40.0f);
            slowAttack = envCoeff (sr, 25.0f);
            slowRelease = envCoeff (sr, 150.0f);
            sagAttack = envCoeff (sr, 15.0f);
            sagRelease = envCoeff (sr, 150.0f);
        }

        void reset() noexcept
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                for (auto& f : pre[ch]) f.reset();
                for (auto& f : post[ch]) f.reset();
                os[ch].reset();
                lowCut[ch].reset(); highCut[ch].reset();
                toneSplit[ch].reset(); dcBlock[ch].reset();
                sawInterstage[ch].reset();
            }
            envFast = envSlow = sag = 0.0f;
            dynGain = 1.0f;
        }

        static float lowAmountFor (float hz) noexcept  { return std::clamp (std::log2 (hz / 20.0f) / 0.3219f, 0.0f, 1.0f); }
        static float highAmountFor (float hz) noexcept { return std::clamp (std::log2 (20000.0f / hz) / 0.3219f, 0.0f, 1.0f); }

        void setTargets (const Targets& t, bool jump) noexcept
        {
            // drive and compensation are smoothed in dB: smoothing the two gains linearly
            // would let their product overshoot (a level jump) while a knob moves
            const float g = gainToDb (driveGain (type, t.drive01)), c = gainToDb (compensationGain (type, t.drive01));
            const float tl = dbToGain (-4.5f * t.tone), th = dbToGain (4.5f * t.tone);
            const float values[] { g, c, tl, th, t.dynamics, t.bias01, lowAmountFor (t.lowCutHz), highAmountFor (t.highCutHz),
                                   std::log (std::max (20.0f, t.lowCutHz)), std::log (std::min (20000.0f, t.highCutHz)) };
            Smoother* smoothers[] { &drive, &comp, &toneLow, &toneHigh, &dyn, &bias, &lowAmount, &highAmount, &lowLog, &highLog };
            for (size_t i = 0; i < std::size (values); ++i)
            {
                if (jump) smoothers[i]->reset (values[i]);
                else      smoothers[i]->setTarget (values[i]);
            }
            if (jump) updateCutoffs();
        }

        void updateCutoffs() noexcept
        {
            const float lo = std::exp (lowLog.getCurrent()), hi = std::min (std::exp (highLog.getCurrent()), (float) (0.45 * sr));
            for (int ch = 0; ch < 2; ++ch)
            {
                lowCut[ch].setCutoff (sr, lo);
                highCut[ch].setCutoff (sr, hi);
            }
        }

        void control (int n) noexcept
        {
            const float lo = lowLog.getCurrent(), hi = highLog.getCurrent();
            if (lowLog.skip (n) != lo || highLog.skip (n) != hi) updateCutoffs();
        }

        // One stereo sample through the type
        void processSample (float inL, float inR, float& outL, float& outR) noexcept
        {
            constexpr float dbToLog = 0.11512925f;   // ln(10) / 20
            const float g = std::exp (drive.next() * dbToLog), c = std::exp (comp.next() * dbToLog);
            const float tl = toneLow.next(), th = toneHigh.next();
            const float d = dyn.next(), b01 = bias.next(), la = lowAmount.next(), ha = highAmount.next();

            float u[2] { inL, inR };
            for (int ch = 0; ch < 2; ++ch)
            {
                if (la > 0.0f) u[ch] += la * (lowCut[ch].highpass (u[ch]) - u[ch]);
                for (auto& f : pre[ch]) u[ch] = f.process (u[ch]);
                u[ch] *= g;
            }

            // The curve's offset (even harmonics) relaxes as the level rises: heavy drive
            // clips both sides alike, so loud parts leave no big offset behind (no thump
            // when they stop). Tube: the gain sags after loud parts and recovers.
            float b = typeBias (type, b01) / (1.0f + envSlow);
            float sagGain = 1.0f;
            const float level = std::max (std::abs (u[0]), std::abs (u[1]));
            if (type == SatType::tube)
            {
                sag += (level > sag ? sagAttack : sagRelease) * (level - sag);
                sag = flushDenormal (sag);
                const float s = std::clamp ((sag - 0.25f) / 1.5f, 0.0f, 1.0f);
                sagGain = 1.0f - 0.3f * s;
            }

            float y[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                float four[Oversampler4x::factor];
                os[ch].up (u[ch] * sagGain, four);
                if (type == SatType::saw)
                {
                    // the filter between the stages rounds the first stage's edges, so the
                    // second one does not fold sharp corners back as aliasing
                    for (float& v : four) v = sawSecond (sawInterstage[ch].lowpass (sawFirst (std::clamp (v, -64.0f, 64.0f), b)));
                }
                else
                {
                    for (float& v : four) v = shapeRaw (type, v, b);
                }
                y[ch] = os[ch].down (four);
            }

            // Dynamics, stereo-linked, from the curve's input level. The curve's output comes
            // `latency` samples later, so the envelopes see every peak a little before it
            // arrives (look-ahead for free).
            const float in = level * sagGain;
            envFast += (in > envFast ? fastAttack : fastRelease) * (in - envFast);
            envSlow += (in > envSlow ? slowAttack : slowRelease) * (in - envSlow);
            envFast = flushDenormal (envFast);
            envSlow = flushDenormal (envSlow);
            dynGain = 1.0f;
            if (d > 0.0f)
            {
                // punch: lift the attacks (fast envelope above the slow one), at most +12 dB
                const float ratio = envFast / std::max (envSlow, 1.0e-6f);
                if (ratio > 1.0f) dynGain = std::pow (std::min (ratio, 4.0f), d);
            }
            else if (d < 0.0f)
            {
                // squash: turn the loud parts down after the curve (up to 2:1 above 0.25)
                constexpr float threshold = 0.25f;
                if (envFast > threshold) dynGain = std::pow (envFast / threshold, 0.5f * d);
            }

            float out[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                float v = dcBlock[ch].highpass (y[ch]);
                for (auto& f : post[ch]) v = f.process (v);
                v *= dynGain * c;
                const float lowPart = toneSplit[ch].lowpass (v);
                v = tl * lowPart + th * (v - lowPart);
                if (ha > 0.0f) v += ha * (highCut[ch].lowpass (v) - v);
                out[ch] = v;
            }
            outL = out[0];
            outR = out[1];
        }
    };

    // ---------------------------------------------------------------------------------

    SaturatorProcessor::SaturatorProcessor() : parameters (registry())
    {
        for (int i = 0; i < numTypes; ++i) engines[(size_t) i] = std::make_unique<Engine> ((SatType) i);
    }

    SaturatorProcessor::~SaturatorProcessor() = default;

    SaturatorProcessor::Targets SaturatorProcessor::readTargets() const noexcept
    {
        Targets t;
        t.drive01 = parameters.get (pDrive) * 0.01f;
        t.tone = parameters.get (pTone) * 0.01f;
        t.dynamics = parameters.get (pDynamics) * 0.01f;
        t.lowCutHz = parameters.get (pLowCut);
        t.highCutHz = parameters.get (pHighCut);
        t.bias01 = parameters.get (pBias) * 0.01f;
        return t;
    }

    FrameParameters SaturatorProcessor::frameParameters() const noexcept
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
        f.linearMix = true;
        return f;
    }

    void SaturatorProcessor::prepare (const ProcessSpec& spec)
    {
        sampleRate = spec.sampleRate > 0 ? spec.sampleRate : 48000.0;
        visual.sampleRate.store (sampleRate, std::memory_order_relaxed);
        for (auto& e : engines) e->prepare (sampleRate);
        typeFade.prepare (sampleRate, typeFadeMs);
        frame.prepare (sampleRate);
        prepared = true;
        reset();
    }

    void SaturatorProcessor::reset() noexcept
    {
        if (! prepared) return;
        activeEngine = std::clamp ((int) parameters.get (pType), 0, numTypes - 1);
        fadingEngine = -1;
        typeFade.reset (1.0f);
        frame.reset (frameParameters());
        const auto t = readTargets();
        for (auto& e : engines)
        {
            e->reset();
            e->setTargets (t, true);
        }
        dryDelay.fill ({});
        dryPos = 0;
        controlPhase = 0;
    }

    void SaturatorProcessor::process (float* const* channels, int numChannels, int numSamples,
                                      const TransportInfo&) noexcept
    {
        if (! prepared || numSamples <= 0 || numChannels <= 0 || channels == nullptr) return;
        ScopedFlushDenormals noDenormals;

        const int type = std::clamp ((int) parameters.get (pType), 0, numTypes - 1);
        const auto t = readTargets();
        frame.setTargets (frameParameters());

        // Start a crossfade when the type changes (one at a time; a further change during
        // a fade is picked up when the current fade has finished).
        if (type != activeEngine && fadingEngine < 0)
        {
            fadingEngine = activeEngine;
            activeEngine = type;
            engines[(size_t) activeEngine]->reset();
            engines[(size_t) activeEngine]->setTargets (t, true);
            typeFade.reset (0.0f);
            typeFade.setTarget (1.0f);
        }
        engines[(size_t) activeEngine]->setTargets (t, false);
        if (fadingEngine >= 0) engines[(size_t) fadingEngine]->setTargets (t, false);

        Engine& active = *engines[(size_t) activeEngine];
        Engine* fading = fadingEngine >= 0 ? engines[(size_t) fadingEngine].get() : nullptr;

        float* left  = channels[0];
        float* right = numChannels > 1 ? channels[1] : nullptr;
        float inputPeak = 0.0f;
        constexpr int latency = Oversampler4x::latency;

        // Control blocks sit on a fixed grid of `controlInterval` samples that carries on
        // across host blocks, so the result does not depend on the host's block size.
        for (int start = 0; start < numSamples;)
        {
            const int n = std::min (controlInterval - controlPhase, numSamples - start);
            if (controlPhase == 0)
            {
                active.control (controlInterval);
                if (fading != nullptr) fading->control (controlInterval);
                frame.beginControlBlock (controlInterval);
            }

            for (int i = start; i < start + n; ++i)
            {
                const auto s = frame.input (left[i], right != nullptr ? right[i] : left[i]);
                inputPeak = std::max ({ inputPeak, std::abs (s.wetL), std::abs (s.wetR) });

                float wetL = 0.0f, wetR = 0.0f;
                active.processSample (s.wetL, s.wetR, wetL, wetR);
                if (fading != nullptr)
                {
                    const float x = typeFade.next();
                    float fl = 0.0f, fr = 0.0f;
                    fading->processSample (s.wetL, s.wetR, fl, fr);
                    // equal-gain fade: both types are correlated with each other
                    wetL = wetL * x + fl * (1.0f - x);
                    wetR = wetR * x + fr * (1.0f - x);
                }

                // the dry side, delayed like the oversampled wet side
                dryDelay[(size_t) dryPos] = s;
                const auto& dry = dryDelay[(size_t) ((dryPos + delaySize - latency) % delaySize)];
                dryPos = (dryPos + 1) % delaySize;

                float oL = 0.0f, oR = 0.0f;
                frame.output (dry, wetL, wetR, oL, oR);
                if (right != nullptr) { left[i] = oL; right[i] = oR; }
                else                  { left[i] = 0.5f * (oL + oR); }
            }

            start += n;
            controlPhase = (controlPhase + n) % controlInterval;
            if (controlPhase != 0) continue;   // the host block ended inside a control block

            frame.endControlBlock();
            if (fading != nullptr && ! typeFade.isActive())
            {
                fadingEngine = -1;
                fading = nullptr;
            }
        }

        for (int c = 2; c < numChannels; ++c)
            for (int i = 0; i < numSamples; ++i) channels[c][i] = 0.0f;

        publishVisuals (inputPeak);
    }

    void SaturatorProcessor::publishVisuals (float inputPeak) noexcept
    {
        const Engine& e = *engines[(size_t) activeEngine];
        constexpr auto relaxed = std::memory_order_relaxed;
        frame.publish (visual);
        visual.type.store (activeEngine, relaxed);
        visual.drive.store (parameters.get (pDrive) * 0.01f, relaxed);
        visual.bias.store (parameters.get (pBias) * 0.01f, relaxed);
        visual.tone.store (parameters.get (pTone) * 0.01f, relaxed);
        visual.dynamics.store (parameters.get (pDynamics) * 0.01f, relaxed);
        visual.inputLevel.store (inputPeak, relaxed);
        visual.dynamicsGainDb.store (gainToDb (std::max (1.0e-6f, e.dynGain)), relaxed);
        visual.sag.store (e.type == SatType::tube ? std::clamp ((e.sag - 0.25f) / 1.5f, 0.0f, 1.0f) : 0.0f, relaxed);
        visual.blockCounter.fetch_add (1, relaxed);
    }
}
