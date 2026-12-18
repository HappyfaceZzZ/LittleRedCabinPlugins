#pragma once

// 4x oversampling for non-linear processing (saturation), one channel.
//
// Two cascaded linear-phase FIR half-band stages (Kaiser-windowed sinc, about 80 dB
// stop band): 47 taps between 1x and 2x, 23 taps between 2x and 4x. Only the non-zero
// taps are computed. Linear phase means the wet signal is an exact delayed copy of the
// input as long as the processing in between is linear, so it can be mixed with a dry
// signal delayed by `latency` samples without comb filtering. One extra sample of delay
// at 4x makes the round trip a whole number of base-rate samples.
//
// Usage per base-rate sample: up (x, four) -> process four[0..3] -> down (four).
// No allocation after construction, no JUCE.

#include "AudioUtilities.h"
#include <array>

namespace lrc::dsp
{
    template <int Taps>
    class HalfbandFir
    {
    public:
        static_assert (Taps % 4 == 3, "a half-band FIR has 4k+3 taps");
        static constexpr int centre = (Taps - 1) / 2;

        HalfbandFir()
        {
            // Kaiser-windowed sinc with its cutoff at a quarter of the (fast) rate:
            // every second tap away from the centre is exactly zero.
            constexpr double beta = 7.86;   // ~80 dB stop band
            auto bessel0 = [] (double x)
            {
                double sum = 1.0, term = 1.0;
                for (int k = 1; k < 32; ++k) { term *= (x / (2.0 * k)) * (x / (2.0 * k)); sum += term; }
                return sum;
            };
            double h[Taps] {}, total = 0.0;
            for (int n = 0; n < Taps; ++n)
            {
                const int m = n - centre;
                const double sinc = m == 0 ? 0.5 : std::sin (3.14159265358979323846 * m * 0.5) / (3.14159265358979323846 * m);
                const double r = (double) m / centre;
                h[n] = sinc * bessel0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / bessel0 (beta);
                total += h[n];
            }
            numTaps = 0;
            for (int n = 0; n < Taps; ++n)
            {
                const int m = n - centre;
                if (m != 0 && m % 2 == 0) continue;
                offsets[(size_t) numTaps] = n;
                coeffs[(size_t) numTaps] = (float) (h[n] / total);   // DC gain exactly 1
                ++numTaps;
            }
        }

        void reset() noexcept { buffer.fill (0.0f); pos = 0; }

        void push (float x) noexcept
        {
            pos = (pos + 1) % Taps;
            buffer[(size_t) pos] = x;
            buffer[(size_t) (pos + Taps)] = x;   // mirrored, so reads never wrap
        }

        // Output for the newest sample pushed.
        float output() const noexcept
        {
            const float* b = buffer.data() + pos + Taps;   // b[-n] = sample pushed n ago
            float y = 0.0f;
            for (int i = 0; i < numTaps; ++i) y += coeffs[(size_t) i] * b[-offsets[(size_t) i]];
            return y;
        }

    private:
        std::array<float, 2 * Taps> buffer {};
        std::array<float, Taps> coeffs {};
        std::array<int, Taps> offsets {};
        int numTaps = 0, pos = 0;
    };

    class Oversampler4x
    {
    public:
        static constexpr int factor = 4;
        // Round-trip delay in base-rate samples (checked by the DSP tests).
        static constexpr int latency = 28;

        void reset() noexcept
        {
            upA.reset(); upB.reset(); downB.reset(); downA.reset();
            extra = 0.0f;
        }

        // One base-rate sample in, four samples at 4x out.
        void up (float x, float* four) noexcept
        {
            float two[2];
            upA.push (2.0f * x); two[0] = upA.output();
            upA.push (0.0f);     two[1] = upA.output();
            for (int i = 0; i < 2; ++i)
            {
                upB.push (2.0f * two[i]); four[2 * i]     = upB.output();
                upB.push (0.0f);          four[2 * i + 1] = upB.output();
            }
        }

        // Four samples at 4x in, one base-rate sample out.
        float down (const float* four) noexcept
        {
            float two[2];
            for (int i = 0; i < 2; ++i)
            {
                // one sample of delay at 4x, so the round trip is a whole base-rate sample
                const float a = extra, b = four[2 * i];
                extra = four[2 * i + 1];
                downB.push (a);
                downB.push (b);
                two[i] = downB.output();
            }
            downA.push (two[0]);
            downA.push (two[1]);
            return downA.output();
        }

    private:
        HalfbandFir<47> upA, downA;   // 1x <-> 2x
        HalfbandFir<23> upB, downB;   // 2x <-> 4x
        float extra = 0.0f;
    };
}
