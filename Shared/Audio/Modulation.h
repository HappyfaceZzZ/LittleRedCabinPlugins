#pragma once

// Modulation sources: a phase-accumulator LFO with several shapes, and a smooth
// random "drift" source for slow organic movement. Both run per sample and are
// sample-rate independent.

#include "AudioUtilities.h"

namespace lrc::dsp
{
    enum class LfoShape { sine, roundedTriangle };

    // sin(2*pi*p) for p in cycles: parabolic approximation with one refinement step
    // (max error ~0.001, continuous value and slope). Cheap enough to evaluate for
    // every voice and channel at audio rate; the slope continuity keeps the pitch
    // movement of a modulated delay smooth.
    inline float fastSinCycles (double p) noexcept
    {
        float x = (float) (p - std::floor (p + 0.5));          // -0.5 .. 0.5
        float y = 8.0f * x - 16.0f * x * std::abs (x);           // parabola through the sine's zeros/peaks
        return 0.225f * (y * std::abs (y) - y) + y;
    }

    // Evaluates an LFO shape at a phase in cycles (any real value). Output is -1..1.
    inline float lfoValue (LfoShape shape, double phase) noexcept
    {
        const double p = phase - std::floor (phase);
        switch (shape)
        {
            case LfoShape::roundedTriangle:
            {
                // Triangle with softened peaks: a constant slope (steady pitch offset)
                // through 85 % of the cycle, then a parabolic turn instead of the corner
                // "jump" of a pure triangle (an integrated astable square, as in BBD
                // choruses). Max slope 4 / 0.925 per cycle.
                const float t = (float) (p < 0.5 ? 4.0 * p - 1.0 : 3.0 - 4.0 * p);
                constexpr float a = 0.85f, peak = 0.5f * (1.0f + a);
                const float u = std::abs (t);
                const float y = u <= a ? u : a + (u - a) - (u - a) * (u - a) / (2.0f * (1.0f - a));
                return std::copysign (y / peak, t);
            }
            case LfoShape::sine:
            default:
                return fastSinCycles (p);
        }
    }

    class Lfo
    {
    public:
        void prepare (double sr) noexcept { sampleRate = sr; }
        void setPhase (double cycles) noexcept { phase = cycles - std::floor (cycles); }
        double getPhase() const noexcept { return phase; }

        // Advances the phase by one sample at the given frequency.
        void advance (float hz) noexcept
        {
            phase += (double) hz / sampleRate;
            if (phase >= 1.0) phase -= std::floor (phase);
        }
        // Value at the current phase plus an offset (cycles).
        float value (LfoShape shape, double offsetCycles = 0.0) const noexcept
        {
            return lfoValue (shape, phase + offsetCycles);
        }

    private:
        double sampleRate = 48000.0, phase = 0.0;
    };

    // Smooth random walk: picks a new random target at `rate` Hz and glides to it
    // with a cosine segment, so the output is continuous with a continuous slope.
    // Deterministic for a given seed. Output is -1..1.
    class Drift
    {
    public:
        void prepare (double sr, std::uint64_t seed) noexcept
        {
            sampleRate = sr;
            rng.setSeed (seed);
            from = rng.nextBipolar();
            to   = rng.nextBipolar();
            pos  = rng.nextDouble();
        }
        void reset() noexcept { pos = 0.0; from = to; to = rng.nextBipolar(); }

        // Advances by n samples (drift is slow, so control rate is enough).
        float advance (float hz, int n) noexcept
        {
            pos += (double) hz * (double) n / sampleRate;
            while (pos >= 1.0)
            {
                pos -= 1.0;
                from = to;
                to   = rng.nextBipolar();
            }
            const float w = 0.5f - 0.5f * std::cos (pi * (float) pos);
            current = from + (to - from) * w;
            return current;
        }
        float getCurrent() const noexcept { return current; }

    private:
        Random rng;
        double sampleRate = 48000.0, pos = 0.0;
        float from = 0.0f, to = 0.0f, current = 0.0f;
    };
}
