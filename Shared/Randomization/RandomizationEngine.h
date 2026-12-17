#pragma once

// Interprets a RandomizationProfile against an effect's ParameterRegistry.
//
// Properties (all covered by tests):
//  - Deterministic: the same seed, values, locks and intensity give the same result
//    on every platform (own PRNG, no std distributions).
//  - Each parameter draws from its own stream (seed hashed with the parameter id), so
//    locking one parameter does not change what the others get.
//  - intensity 0 returns the current values unchanged; intensity 1 lands anywhere in
//    the profile's ranges; in between, values move part of the way (in the
//    parameter's perceptual, normalised domain).
//  - Locked parameters are never written, not even by dependencies or gain rules.
//  - Parameters the profile does not mention are left alone.

#include "RandomizationProfile.h"
#include "../Parameters/ParameterRegistry.h"
#include "../Audio/AudioUtilities.h"

namespace lrc::random
{
    struct RandomizeOptions
    {
        float intensity = 1.0f;          // 0..1
        std::uint64_t seed = 1;
        std::vector<bool> locked;        // per registry index; missing = unlocked
    };

    class RandomizationEngine
    {
    public:
        static std::vector<float> apply (const params::ParameterRegistry& registry,
                                         const std::vector<float>& current,
                                         const RandomizationProfile& profile,
                                         const RandomizeOptions& options)
        {
            std::vector<float> out = current;
            out.resize ((size_t) registry.size(), 0.0f);
            const float intensity = std::clamp (std::isfinite (options.intensity) ? options.intensity : 0.0f, 0.0f, 1.0f);
            if (intensity <= 0.0f) return out;

            auto isLocked = [&] (int i) { return i >= 0 && (size_t) i < options.locked.size() && options.locked[(size_t) i]; };

            for (int i = 0; i < registry.size(); ++i)
            {
                const auto& def = registry[i];
                const auto* c = profile.find (def.id);
                if (c == nullptr || isLocked (i)) continue;

                dsp::Random rng (options.seed ^ dsp::hashString (def.id.c_str()));

                if (def.isChoice() || def.isToggle() || ! c->choices.empty())
                {
                    // A discrete value (or a numeric one limited to listed values, e.g.
                    // musical intervals) changes with probability = intensity.
                    const float roll = rng.nextFloat();
                    const int pick = pickChoice (*c, rng);
                    if (pick >= 0 && roll < intensity) out[(size_t) i] = def.clamp ((float) pick);
                    continue;
                }

                const float lo = def.toNormalised (std::max (def.minValue, c->minValue));
                const float hi = def.toNormalised (std::min (def.maxValue, c->maxValue));
                const float centre = std::isfinite (c->centre) ? def.toNormalised (c->centre) : 0.5f * (lo + hi);

                // Blend of a uniform draw and a triangular draw around the centre.
                const float u = rng.nextFloat();
                const float t = 0.5f * (rng.nextFloat() + rng.nextFloat());   // triangular 0..1, peak 0.5
                const float uniformValue = lo + u * (hi - lo);
                const float clustered = t < 0.5f ? lo + (centre - lo) * (t * 2.0f)
                                                 : centre + (hi - centre) * ((t - 0.5f) * 2.0f);
                const float bias = std::clamp (c->bias, 0.0f, 1.0f);
                const float target = uniformValue + (clustered - uniformValue) * bias;

                const float now = def.toNormalised (out[(size_t) i]);
                out[(size_t) i] = def.fromNormalised (now + (target - now) * intensity);
            }

            // Dependencies (in profile order)
            for (auto& d : profile.dependencies)
            {
                const int w = registry.indexOf (d.whenId), t = registry.indexOf (d.targetId);
                if (w < 0 || t < 0 || isLocked (t)) continue;
                const float v = out[(size_t) w];
                const bool hit = d.when == Dependency::When::above ? v > d.threshold : v < d.threshold;
                if (hit) out[(size_t) t] = registry[t].clamp (std::clamp (out[(size_t) t], d.minValue, d.maxValue));
            }

            // Gain rules (move towards the compensated gain by the same intensity)
            for (auto& g : profile.gainRules)
            {
                const int t = registry.indexOf (g.targetId);
                if (t < 0 || isLocked (t)) continue;
                float sum = 0.0f;
                for (auto& term : g.terms)
                {
                    const int s = registry.indexOf (term.sourceId);
                    if (s >= 0) sum += term.coefficient * std::pow (std::abs (out[(size_t) s]), term.exponent);
                }
                const float target = std::clamp (sum, g.minValue, g.maxValue);
                const float now = out[(size_t) t];
                out[(size_t) t] = registry[t].clamp (now + (target - now) * intensity);
            }
            return out;
        }

    private:
        static int pickChoice (const ParameterConstraint& c, dsp::Random& rng)
        {
            if (c.choices.empty()) return -1;
            float total = 0.0f;
            for (size_t k = 0; k < c.choices.size(); ++k) total += k < c.weights.size() ? c.weights[k] : 1.0f;
            float r = rng.nextFloat() * total;
            for (size_t k = 0; k < c.choices.size(); ++k)
            {
                r -= k < c.weights.size() ? c.weights[k] : 1.0f;
                if (r < 0.0f) return c.choices[k];
            }
            return c.choices.back();
        }
    };
}
