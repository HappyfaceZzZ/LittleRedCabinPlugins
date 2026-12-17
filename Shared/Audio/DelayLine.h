#pragma once

// Fractional delay line with 4-point, 3rd-order Hermite interpolation.
// Hermite keeps the high-frequency response flat enough for modulated delays and
// does not produce the zipper/aliasing artefacts of linear interpolation when the
// read position moves. All memory is allocated in prepare().

#include "AudioUtilities.h"
#include <vector>

namespace lrc::dsp
{
    class DelayLine
    {
    public:
        // Allocates room for at least maxDelaySamples (+ interpolation margin).
        void prepare (int maxDelaySamples)
        {
            int size = 16;
            while (size < maxDelaySamples + 8) size <<= 1;
            buffer.assign ((size_t) size, 0.0f);
            mask = size - 1;
            writePos = 0;
        }

        void reset() noexcept { std::fill (buffer.begin(), buffer.end(), 0.0f); writePos = 0; }

        int getMaxDelay() const noexcept { return mask - 4; }

        void push (float x) noexcept
        {
            writePos = (writePos + 1) & mask;
            buffer[(size_t) writePos] = x;
        }

        // Reads the sample written `delay` samples ago (delay >= 1). Clamped to the
        // valid range so a bad modulation value can never read outside the buffer.
        float read (float delay) const noexcept
        {
            delay = std::clamp (delay, 1.0f, (float) getMaxDelay());
            const int   whole = (int) delay;
            const float frac  = delay - (float) whole;
            const int   i0    = writePos - whole;

            const float xm1 = buffer[(size_t) ((i0 + 1) & mask)];
            const float x0  = buffer[(size_t) ( i0      & mask)];
            const float x1  = buffer[(size_t) ((i0 - 1) & mask)];
            const float x2  = buffer[(size_t) ((i0 - 2) & mask)];

            // Hermite (Catmull-Rom) between x0 and x1
            const float c1 = 0.5f * (x1 - xm1);
            const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
            const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
            return ((c3 * frac + c2) * frac + c1) * frac + x0;
        }

    private:
        std::vector<float> buffer;
        int mask = 0, writePos = 0;
    };
}
