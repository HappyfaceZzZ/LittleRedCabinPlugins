#pragma once

// EffectFrame: the processing every Little Red Cabin effect wraps around its own sound.
//
//   input -> sanitise -> focus band split -> [ wet input limit -> effect ] -> equal-power mix
//         -> + parts outside the band -> auto gain x output -> delta -> click-free bypass -> output
//
// The effect only turns a (band-limited, bounded) stereo input into a wet signal; mix,
// band, level matching, output and bypass behave identically in every effect and in
// FLORA. Usage per block:
//
//   frame.setTargets (frameParameters);
//   for each control block of n samples:
//       frame.beginControlBlock (n);
//       for each sample:
//           auto s = frame.input (left, right);          // s.wetL / s.wetR feed the effect
//           frame.output (s, wetL, wetR, outL, outR);    // mixes, levels, bypasses
//       frame.endControlBlock();
//   frame.publish (visualState);
//
// Mix 0 %, output 0 dB, band off and not bypassed is a bit-exact pass-through.
// No allocation, no locks; JUCE-free.

#include "AutoGain.h"
#include "FocusBand.h"
#include "ParameterSmoothing.h"
#include <atomic>
#include <cstdint>

namespace lrc::dsp
{
    // Values the frame publishes once per block for meters and displays (plain
    // atomics: a reader seeing two blocks mixed only draws, nothing else).
    struct FrameVisualState
    {
        std::atomic<float> mix { 0 };
        std::atomic<bool>  bypassed { false };
        std::atomic<bool>  delta { false };
        std::atomic<float> autoGainDb { 0 };      // current auto gain correction
        std::atomic<bool>  bandOn { false };
        std::atomic<float> bandLowHz { 200 }, bandHighHz { 5000 };   // effective (ordered) edges
        std::atomic<float> inPeak[2]  { 0, 0 };    // max since the UI last read it
        std::atomic<float> outPeak[2] { 0, 0 };
        std::atomic<std::uint32_t> blockCounter { 0 };
    };

    // The frame's share of an effect's parameters, read once per block.
    struct FrameParameters
    {
        float mix01 = 0.0f;
        float outputDb = 0.0f;
        bool  bypassed = false;
        bool  bandOn = false, bandSolo = false;
        float bandLowHz = 200.0f, bandHighHz = 5000.0f;
        bool  autoGain = true;
        bool  delta = false;      // output only what the effect changes (output - input)
        // Linear dry/wet law instead of equal power: for effects whose wet signal is
        // correlated with the dry one (saturation), so 50 % mix does not add +3 dB.
        bool  linearMix = false;
    };

    class EffectFrame
    {
    public:
        // The wet path never sees more than +24 dBFS, so a broken host buffer cannot load
        // delay lines and filters with huge values (the dry path stays untouched).
        static constexpr float wetInputLimit = 16.0f;

        struct Sample
        {
            float xL = 0, xR = 0;        // sanitised input
            float inL = 0, inR = 0;      // what the effect works on (the band, or all of x)
            float restL = 0, restR = 0;  // parts outside the band, added back after the mix
            float wetL = 0, wetR = 0;    // inL / inR limited to +-wetInputLimit: the effect input
        };

        void prepare (double sr) noexcept
        {
            sampleRate = sr > 0 ? sr : 48000.0;
            bypassFade.prepare (sampleRate, 20.0f);
            mixSmoother.prepare (sampleRate, 40.0f);
            outputSmoother.prepare (sampleRate, 40.0f);
            focusBand.prepare (sampleRate);
            autoGain.prepare (sampleRate);
            bandFade.prepare (sampleRate, 30.0f);
            soloFade.prepare (sampleRate, 20.0f);
            deltaFade.prepare (sampleRate, 20.0f);
            bandLowLog.prepare (sampleRate, 60.0f);
            bandHighLog.prepare (sampleRate, 60.0f);
        }

        // Jumps every value to the given settings and clears the filter state.
        void reset (const FrameParameters& p) noexcept
        {
            bypassFade.reset (p.bypassed ? 1.0f : 0.0f);
            mixSmoother.reset (p.mix01);
            outputSmoother.reset (dbToGain (p.outputDb));
            bandFade.reset (p.bandOn ? 1.0f : 0.0f);
            soloFade.reset (p.bandOn && p.bandSolo ? 1.0f : 0.0f);
            deltaFade.reset (p.delta ? 1.0f : 0.0f);
            deltaTarget = p.delta;
            linearMix = p.linearMix;
            bandLowLog.reset (std::log (p.bandLowHz));
            bandHighLog.reset (std::log (p.bandHighHz));
            focusBand.setFrequencies (p.bandLowHz, p.bandHighHz);
            focusBand.reset();
            autoGain.reset();
            autoGain.setEnabled (p.autoGain);
        }

        void setTargets (const FrameParameters& p) noexcept
        {
            mixSmoother.setTarget (p.mix01);
            outputSmoother.setTarget (dbToGain (p.outputDb));
            bypassFade.setTarget (p.bypassed ? 1.0f : 0.0f);
            const bool solo = p.bandOn && p.bandSolo;
            bandFade.setTarget (p.bandOn ? 1.0f : 0.0f);
            soloFade.setTarget (solo ? 1.0f : 0.0f);
            deltaFade.setTarget (p.delta ? 1.0f : 0.0f);
            deltaTarget = p.delta;
            linearMix = p.linearMix;
            bandLowLog.setTarget (std::log (p.bandLowHz));
            bandHighLog.setTarget (std::log (p.bandHighHz));
            autoGain.setEnabled (p.autoGain);
            autoGain.setFrozen (solo);   // soloing a band is a listening aid, not a level change
            bypassedTarget = p.bypassed;
        }

        AutoGain& getAutoGain() noexcept { return autoGain; }
        const FocusBand& getFocusBand() const noexcept { return focusBand; }
        float getMix() const noexcept { return mixSmoother.getCurrent(); }

        void beginControlBlock (int n) noexcept
        {
            const float lo = bandLowLog.getCurrent(), hi = bandHighLog.getCurrent();
            const float nlo = bandLowLog.skip (n), nhi = bandHighLog.skip (n);
            if (nlo != lo || nhi != hi) focusBand.setFrequencies (std::exp (nlo), std::exp (nhi));
            bandInUse = bandFade.getTarget() > 0.0f || bandFade.getCurrent() > 0.0f;
            if (! bandInUse) focusBand.reset();   // starts clean next time it is switched on
            identity = true;    // output == input for this whole control block
            audible = false;    // ... and there was signal (silence proves nothing)
        }

        void endControlBlock() noexcept
        {
            autoGain.update (identity && audible);
        }

        // `right` may equal `left` for a mono input.
        Sample input (float left, float right) noexcept
        {
            Sample s;
            s.xL = sanitise (left);
            s.xR = sanitise (right);
            peakIn[0] = std::max (peakIn[0], std::abs (s.xL));
            peakIn[1] = std::max (peakIn[1], std::abs (s.xR));

            // Focus band: the effect gets (1-k) x + k band; the parts outside the band
            // are added back afterwards. k = 0 leaves the input exactly as it was.
            const float k = bandFade.next();
            const float soloAmount = soloFade.next();
            // The split only runs while the band is on or fading (it costs ~0.3 % CPU).
            FocusBand::Split bl, br;
            if (bandInUse)
            {
                bl = focusBand.process (0, std::clamp (s.xL, -wetInputLimit, wetInputLimit));
                br = focusBand.process (1, std::clamp (s.xR, -wetInputLimit, wetInputLimit));
            }
            s.inL = s.xL + k * (bl.band - s.xL);
            s.inR = s.xR + k * (br.band - s.xR);
            s.restL = k * (bl.below + bl.above) * (1.0f - soloAmount);
            s.restR = k * (br.below + br.above) * (1.0f - soloAmount);
            s.wetL = std::clamp (s.inL, -wetInputLimit, wetInputLimit);
            s.wetR = std::clamp (s.inR, -wetInputLimit, wetInputLimit);
            return s;
        }

        // wetGain scales the wet signal *after* auto gain has measured it (ducking: a
        // dynamic effect the level matching should not chase). 1 = no change.
        void output (const Sample& s, float wetL, float wetR, float& outL, float& outR, float wetGain = 1.0f) noexcept
        {
            wetL = sanitise (wetL);
            wetR = sanitise (wetR);

            const float m = mixSmoother.next();
            const auto g = linearMix ? MixGains { 1.0f - m, m } : equalPowerMix (m);
            const float out = outputSmoother.next();
            const float b = bypassFade.next();
            float preL = s.inL * g.dry + wetL * g.wet + s.restL;
            float preR = s.inR * g.dry + wetR * g.wet + s.restR;

            autoGain.measure (s.xL, s.xR, preL, preR);
            if (wetGain != 1.0f)
            {
                preL = s.inL * g.dry + wetL * wetGain * g.wet + s.restL;
                preR = s.inR * g.dry + wetR * wetGain * g.wet + s.restR;
            }
            identity = identity && preL == s.xL && preR == s.xR;
            audible = audible || std::abs (s.xL) > 1.0e-4f || std::abs (s.xR) > 1.0e-4f;
            const float level = autoGain.next() * out;
            float oL = preL * level;
            float oR = preR * level;
            // Delta: what the effect changes, (output - input) at the output gain. Auto gain
            // is left out on purpose: its level match would otherwise leak the dry signal in.
            const float dk = deltaFade.next();
            if (dk > 0.0f)
            {
                oL += dk * ((preL - s.xL) * out - oL);
                oR += dk * ((preR - s.xR) * out - oR);
            }
            if (b > 0.0f)
            {
                oL = oL * (1.0f - b) + s.xL * b;
                oR = oR * (1.0f - b) + s.xR * b;
            }
            peakOut[0] = std::max (peakOut[0], std::abs (oL));
            peakOut[1] = std::max (peakOut[1], std::abs (oR));
            outL = oL;
            outR = oR;
        }

        // Publishes the frame's values and the peaks of this block (does not bump the
        // block counter: the effect does that after publishing its own values).
        void publish (FrameVisualState& v) noexcept
        {
            constexpr auto relaxed = std::memory_order_relaxed;
            v.autoGainDb.store (gainToDb (std::max (1.0e-6f, autoGain.getCurrentGain())), relaxed);
            v.bandOn.store (bandFade.getTarget() > 0.5f, relaxed);
            v.bandLowHz.store (focusBand.getLowHz(), relaxed);
            v.bandHighHz.store (focusBand.getHighHz(), relaxed);
            v.mix.store (mixSmoother.getCurrent(), relaxed);
            v.bypassed.store (bypassedTarget, relaxed);
            v.delta.store (deltaTarget, relaxed);
            for (int c = 0; c < 2; ++c)
            {
                auto bumpMax = [] (std::atomic<float>& a, float x)
                {
                    float prev = a.load (relaxed);
                    while (x > prev && ! a.compare_exchange_weak (prev, x, relaxed)) {}
                };
                bumpMax (v.inPeak[c], peakIn[c]);
                bumpMax (v.outPeak[c], peakOut[c]);
                peakIn[c] = peakOut[c] = 0.0f;
            }
        }

    private:
        double sampleRate = 48000.0;
        Ramp bypassFade;                       // 1 = fully bypassed
        Smoother mixSmoother, outputSmoother;
        FocusBand focusBand;
        AutoGain autoGain;
        Ramp bandFade, soloFade;               // 1 = band processing / solo fully on
        Ramp deltaFade;                        // 1 = delta fully on
        Smoother bandLowLog, bandHighLog;      // edges in log(Hz), smoothed per control block
        bool bandInUse = false, identity = true, audible = false, bypassedTarget = false, deltaTarget = false;
        bool linearMix = false;
        float peakIn[2] {}, peakOut[2] {};
    };
}
