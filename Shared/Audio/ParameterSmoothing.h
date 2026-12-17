#pragma once

// Parameter smoothing for real-time controls. Sample-rate independent: the time is
// given in milliseconds and converted when the sample rate is known.

#include "AudioUtilities.h"

namespace lrc::dsp
{
    // One-pole exponential smoother. Reaches ~99% of a step after the given time and
    // snaps exactly onto the target once it is within a tiny distance, so a parameter
    // that stops moving becomes bit-exact again (important for Mix = 0 being dry).
    class Smoother
    {
    public:
        void prepare (double sampleRate, float timeMs) noexcept
        {
            const double samples = std::max (1.0, sampleRate * (double) timeMs * 0.001);
            coeff = (float) std::exp (-4.6 / samples);   // 4.6 time constants = 99%
        }
        void reset (float value) noexcept     { current = target = value; }
        void setTarget (float value) noexcept { target = value; }
        float getTarget() const noexcept      { return target; }
        float getCurrent() const noexcept     { return current; }
        bool isSmoothing() const noexcept     { return current != target; }

        float next() noexcept
        {
            if (current == target) return current;
            const float previous = current;
            current = target + (current - target) * coeff;
            // In float, the step can round away to nothing a few ulps from the target
            // (e.g. 1.0000248 -> 1.0 never arrives with long smoothing times), so snap
            // when within reach or when no progress is made any more.
            if (std::abs (current - target) < snapDistance || current == previous) current = target;
            return current;
        }

        // Advances by n samples in one go (used for control-rate values).
        float skip (int n) noexcept
        {
            if (current == target) return current;
            const float previous = current;
            current = target + (current - target) * std::pow (coeff, (float) n);
            if (std::abs (current - target) < snapDistance || current == previous) current = target;
            return current;
        }

    private:
        float current = 0.0f, target = 0.0f, coeff = 0.0f;
        static constexpr float snapDistance = 1.0e-6f;
    };

    // Linear ramp between 0 and 1 for crossfades (bypass, algorithm changes).
    class Ramp
    {
    public:
        void prepare (double sampleRate, float timeMs) noexcept
        {
            step = (float) (1.0 / std::max (1.0, sampleRate * (double) timeMs * 0.001));
        }
        void reset (float value) noexcept { current = target = value; }
        void setTarget (float value) noexcept { target = value; }
        float getTarget() const noexcept { return target; }
        bool isActive() const noexcept { return current != target; }
        float next() noexcept
        {
            if (current < target)      current = std::min (target, current + step);
            else if (current > target) current = std::max (target, current - step);
            return current;
        }
        float getCurrent() const noexcept { return current; }
    private:
        float current = 0.0f, target = 0.0f, step = 0.01f;
    };
}
