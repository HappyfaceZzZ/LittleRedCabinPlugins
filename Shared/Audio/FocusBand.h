#pragma once

// Focus band: a phase-coherent three-way split (Linkwitz-Riley 24 dB/oct) so an
// effect can process one frequency range while the rest passes untouched.
//
//   x -> LR4 @ low  -> below ............................ allpass @ high -> below'
//                   -> rest -> LR4 @ high -> band
//                                         -> above
//
// below' + band + above is an allpass of x: flat magnitude, so with the effect doing
// nothing the output sounds identical to the input. The allpass on the low part
// lines its phase up with the band/above crossover.
//
// Frequencies may change every control block; the TPT filters stay smooth.

#include "Filters.h"
#include "../Parameters/CommonParameters.h"
#include <array>
#include <initializer_list>

namespace lrc::dsp
{
    class FocusBand
    {
    public:
        struct Split { float below = 0.0f, band = 0.0f, above = 0.0f; };

        void prepare (double sr) noexcept
        {
            sampleRate = sr > 0 ? sr : 48000.0;
            setFrequencies (lowHz, highHz);
            reset();
        }
        void reset() noexcept
        {
            for (auto& c : channels)
                for (auto* f : { &c.lo1, &c.loLp, &c.loHp, &c.hi1, &c.hiLp, &c.hiHp, &c.allpass }) f->reset();
        }

        // Keeps the edges ordered, at least bandMinRatio apart, and below Nyquist.
        void setFrequencies (float low, float high) noexcept
        {
            const float nyquistLimit = (float) (sampleRate * 0.45);
            lowHz  = std::clamp (low, params::common::bandMinHz, nyquistLimit / params::common::bandMinRatio);
            highHz = std::clamp (high, lowHz * params::common::bandMinRatio, nyquistLimit);
            for (auto& c : channels)
            {
                for (auto* f : { &c.lo1, &c.loLp, &c.loHp }) f->setCutoff (sampleRate, lowHz, butterworthQ);
                for (auto* f : { &c.hi1, &c.hiLp, &c.hiHp, &c.allpass }) f->setCutoff (sampleRate, highHz, butterworthQ);
            }
        }
        float getLowHz() const noexcept  { return lowHz; }
        float getHighHz() const noexcept { return highHz; }

        Split process (int channel, float x) noexcept
        {
            auto& c = channels[(size_t) (channel & 1)];
            // LR4 = two cascaded Butterworth 2nd-order sections (LP from LP, HP from HP)
            const auto s1 = c.lo1.process (x);
            const float below = c.loLp.lowpass (s1.lp);
            const float rest  = c.loHp.highpass (s1.hp);

            const auto s2 = c.hi1.process (rest);
            Split out;
            out.band  = c.hiLp.lowpass (s2.lp);
            out.above = c.hiHp.highpass (s2.hp);

            // 2nd-order allpass at the high edge (= LR4 LP + HP): x - 2k * bandpass
            const auto a = c.allpass.process (below);
            out.below = below - 2.0f * sqrt2 * a.bp;
            return out;
        }

    private:
        static constexpr float butterworthQ = 0.70710678f;
        static constexpr float sqrt2 = 1.41421356f;   // k = 1/Q for the allpass

        struct Channel { StateVariableFilter lo1, loLp, loHp, hi1, hiLp, hiHp, allpass; };
        std::array<Channel, 2> channels;
        double sampleRate = 48000.0;
        float lowHz = 200.0f, highHz = 5000.0f;
    };
}
