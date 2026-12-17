#pragma once

// Filters for modulated, real-time use.
// The state-variable filter is the topology-preserving (TPT/ZDF) form, which stays
// stable and artefact-free when its cutoff changes every few samples.

#include "AudioUtilities.h"

namespace lrc::dsp
{
    // 12 dB/oct state-variable filter with simultaneous LP / BP / HP outputs.
    class StateVariableFilter
    {
    public:
        void setCutoff (double sampleRate, float hz, float q = 0.7071f) noexcept
        {
            hz = std::clamp (hz, 5.0f, (float) (sampleRate * 0.49));
            g  = std::tan (pi * hz / (float) sampleRate);
            k  = 1.0f / std::max (0.05f, q);
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }
        void reset() noexcept { ic1 = ic2 = 0.0f; }

        struct Out { float lp, bp, hp; };
        Out process (float x) noexcept
        {
            const float v3 = x - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = flushDenormal (2.0f * v1 - ic1);
            ic2 = flushDenormal (2.0f * v2 - ic2);
            return { v2, v1, x - k * v1 - v2 };
        }
        float lowpass (float x) noexcept  { return process (x).lp; }
        float highpass (float x) noexcept { return process (x).hp; }

    private:
        float g = 0.0f, k = 1.414f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f;
        float ic1 = 0.0f, ic2 = 0.0f;
    };

    // 6 dB/oct one-pole low-pass (also gives the matching high-pass).
    class OnePole
    {
    public:
        void setCutoff (double sampleRate, float hz) noexcept
        {
            hz = std::clamp (hz, 1.0f, (float) (sampleRate * 0.49));
            const float g = std::tan (pi * hz / (float) sampleRate);
            a = g / (1.0f + g);
        }
        void reset() noexcept { s = 0.0f; }
        float lowpass (float x) noexcept
        {
            const float v = a * (x - s);
            const float y = v + s;
            s = flushDenormal (y + v);
            return y;
        }
        float highpass (float x) noexcept { return x - lowpass (x); }
    private:
        float a = 0.0f, s = 0.0f;
    };
}
