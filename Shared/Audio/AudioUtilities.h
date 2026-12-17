#pragma once

// Little Red Cabin shared audio utilities.
// Plain C++ (no JUCE) so the DSP can be used by the standalone plugin wrappers, the
// future FLORA host and the console tests alike. Everything here is real-time safe.

#include <algorithm>
#include <cmath>
#include <cstdint>

#if defined(_M_X64) || defined(__x86_64__) || defined(_M_IX86) || defined(__i386__)
 #include <immintrin.h>
 #define LRC_HAS_SSE 1
#else
 #define LRC_HAS_SSE 0
#endif

namespace lrc::dsp
{
    inline constexpr float pi    = 3.14159265358979323846f;
    inline constexpr float twoPi = 6.28318530717958647692f;

    inline float dbToGain (float db) noexcept     { return std::pow (10.0f, db * 0.05f); }
    inline float gainToDb (float g) noexcept      { return g > 1.0e-9f ? 20.0f * std::log10 (g) : -180.0f; }

    // Replaces NaN / inf with 0 so a single bad sample from a host cannot poison the
    // feedback paths and filter states.
    inline float sanitise (float x) noexcept      { return std::isfinite (x) ? x : 0.0f; }

    // Flushes values that are too small to hear to zero. Used on recursive state
    // (filters, feedback) as a second line of defence next to FTZ/DAZ.
    inline float flushDenormal (float x) noexcept { return std::abs (x) < 1.0e-15f ? 0.0f : x; }

    // Sets flush-to-zero / denormals-are-zero for the scope (x86). Restores on exit.
    class ScopedFlushDenormals
    {
    public:
        ScopedFlushDenormals() noexcept
        {
           #if LRC_HAS_SSE
            previous = _mm_getcsr();
            _mm_setcsr (previous | 0x8040u);   // FTZ | DAZ
           #endif
        }
        ~ScopedFlushDenormals() noexcept
        {
           #if LRC_HAS_SSE
            _mm_setcsr (previous);
           #endif
        }
        ScopedFlushDenormals (const ScopedFlushDenormals&) = delete;
        ScopedFlushDenormals& operator= (const ScopedFlushDenormals&) = delete;
    private:
        unsigned int previous = 0;
    };

    // Smooth, bounded saturation: tanh-like rational approximation that is exactly
    // linear around zero and never exceeds +-1. Cheap enough for every sample.
    inline float softClip (float x) noexcept
    {
        x = std::clamp (x, -3.0f, 3.0f);
        const float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }

    // Equal-power dry/wet law. At mix = 0 the dry gain is exactly 1 and the wet gain
    // exactly 0; for decorrelated wet signals the summed power stays constant.
    struct MixGains { float dry, wet; };
    inline MixGains equalPowerMix (float mix01) noexcept
    {
        if (mix01 <= 0.0f) return { 1.0f, 0.0f };
        if (mix01 >= 1.0f) return { 0.0f, 1.0f };
        return { std::cos (mix01 * pi * 0.5f), std::sin (mix01 * pi * 0.5f) };
    }

    // Small deterministic PRNG (SplitMix64 seeding + xorshift). Unlike the standard
    // library distributions its output is identical on every compiler and platform,
    // which the randomizer and the modulation drift rely on.
    class Random
    {
    public:
        explicit Random (std::uint64_t seed = 0x9E3779B97F4A7C15ull) noexcept { setSeed (seed); }
        void setSeed (std::uint64_t seed) noexcept
        {
            std::uint64_t z = seed + 0x9E3779B97F4A7C15ull;
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            state = (z ^ (z >> 31)) | 1ull;
        }
        std::uint64_t next() noexcept
        {
            state ^= state << 13; state ^= state >> 7; state ^= state << 17;
            return state;
        }
        // Uniform in [0, 1)
        double nextDouble() noexcept { return (double) (next() >> 11) * (1.0 / 9007199254740992.0); }
        float  nextFloat() noexcept  { return (float) nextDouble(); }
        // Uniform in [-1, 1)
        float  nextBipolar() noexcept { return nextFloat() * 2.0f - 1.0f; }
    private:
        std::uint64_t state = 1;
    };

    // Stable 64-bit FNV-1a hash for strings (used to derive per-parameter seeds).
    inline std::uint64_t hashString (const char* s) noexcept
    {
        std::uint64_t h = 1469598103934665603ull;
        for (; *s != 0; ++s) { h ^= (unsigned char) *s; h *= 1099511628211ull; }
        return h;
    }
}
