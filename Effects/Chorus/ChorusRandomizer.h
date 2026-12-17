#pragma once

// Chorus sound characters for the shared randomization engine. Pure data: every
// profile is a table of musical ranges, dependencies and gain rules.

#include "ChorusParameters.h"
#include "../../Shared/Randomization/RandomizationEngine.h"

namespace lrc::chorus
{
    inline const std::vector<random::RandomizationProfile>& randomizationProfiles()
    {
        using random::ParameterConstraint;
        using random::Dependency;
        using random::GainRule;
        using W = Dependency::When;

        static const std::vector<random::RandomizationProfile> profiles = []
        {
            // Rules shared by every profile: keep pitch movement musical when the
            // delay is short, the rate fast or the feedback strong, and pull the output
            // down a little as feedback and colour add energy.
            const std::vector<Dependency> safety {
                { ids::delay,    W::below, 4.0f,   ids::depth, 0.0f, 60.0f },
                { ids::rate,     W::above, 3.0f,   ids::depth, 0.0f, 55.0f },
                { ids::feedback, W::above, 50.0f,  ids::depth, 0.0f, 70.0f },
                { ids::feedback, W::below, -50.0f, ids::depth, 0.0f, 70.0f },
            };
            const std::vector<GainRule> gain {
                { ids::output, { { ids::feedback, -0.0004f, 2.0f }, { ids::color, -0.015f, 1.0f } }, -6.0f, 0.0f },
            };

            auto c = [] (const char* id, float lo, float hi, float bias = 0.4f, float centre = NAN)
            {
                ParameterConstraint p; p.id = id; p.minValue = lo; p.maxValue = hi; p.bias = bias; p.centre = centre;
                return p;
            };
            auto algo = [] (std::vector<int> choices, std::vector<float> weights)
            {
                ParameterConstraint p; p.id = ids::algorithm; p.choices = std::move (choices); p.weights = std::move (weights);
                return p;
            };

            std::vector<random::RandomizationProfile> v;
            v.push_back ({ "subtle", "Subtle", "Low depth, slow movement, low mix, almost no feedback.",
                { algo ({ 0, 2 }, { 0.6f, 0.4f }),
                  c (ids::rate, 0.15f, 0.8f, 0.5f, 0.35f), c (ids::depth, 10, 35), c (ids::delay, 6, 16),
                  c (ids::feedback, -8, 10, 0.6f, 0.0f), c (ids::spread, 50, 85), c (ids::mix, 12, 28),
                  c (ids::drift, 5, 25), c (ids::color, 0, 20), c (ids::highCut, 9000, 16000) },
                safety, gain });
            v.push_back ({ "warm", "Warm", "Classic chorus, darker wet signal, gentle colour.",
                { algo ({ 0 }, { 1 }),
                  c (ids::rate, 0.3f, 1.2f), c (ids::depth, 25, 50), c (ids::delay, 10, 22), c (ids::feedback, 0, 25),
                  c (ids::spread, 55, 90), c (ids::mix, 25, 45), c (ids::highCut, 4500, 9000), c (ids::color, 25, 55),
                  c (ids::drift, 15, 40), c (ids::lowCut, 60, 150) },
                safety, gain });
            v.push_back ({ "lush", "Lush", "Ensemble voices, moderate depth, wide spread.",
                { algo ({ 1 }, { 1 }),
                  c (ids::rate, 0.3f, 1.4f), c (ids::depth, 40, 70), c (ids::delay, 12, 28), c (ids::feedback, -10, 20),
                  c (ids::spread, 80, 100), c (ids::mix, 35, 55), c (ids::drift, 25, 55), c (ids::highCut, 9000, 18000),
                  c (ids::phase, 80, 150) },
                safety, gain });
            v.push_back ({ "vintage", "Vintage", "Classic mode, drifting modulation, analog colour, warm filtering.",
                { algo ({ 0 }, { 1 }),
                  c (ids::rate, 0.4f, 1.5f), c (ids::depth, 30, 60), c (ids::delay, 8, 18), c (ids::feedback, 5, 35),
                  c (ids::spread, 40, 80), c (ids::mix, 30, 50), c (ids::drift, 30, 60), c (ids::color, 40, 80),
                  c (ids::highCut, 3500, 7500), c (ids::lowCut, 80, 200) },
                safety, gain });
            v.push_back ({ "wide", "Wide", "Dimension mode, high spread, restrained depth.",
                { algo ({ 2 }, { 1 }),
                  c (ids::rate, 0.15f, 0.6f), c (ids::depth, 15, 45), c (ids::delay, 8, 20), c (ids::feedback, -5, 5, 0.6f, 0.0f),
                  c (ids::spread, 80, 100), c (ids::mix, 30, 55), c (ids::highCut, 10000, 20000), c (ids::color, 0, 20) },
                safety, gain });
            v.push_back ({ "dreamy", "Dreamy", "Slow movement, longer delays, rich stereo and more wet signal.",
                { algo ({ 1, 0 }, { 0.7f, 0.3f }),
                  c (ids::rate, 0.08f, 0.45f), c (ids::depth, 45, 80), c (ids::delay, 18, 35), c (ids::feedback, 10, 40),
                  c (ids::spread, 75, 100), c (ids::mix, 45, 70), c (ids::drift, 30, 70), c (ids::highCut, 5000, 11000),
                  c (ids::phase, 90, 180) },
                safety, gain });
            v.push_back ({ "experimental", "Experimental", "Adventurous modulation and feedback, still stable.",
                { algo ({ 0, 1, 2 }, { 1, 1, 1 }),
                  c (ids::rate, 0.5f, 8.0f, 0.0f), c (ids::depth, 50, 100, 0.0f), c (ids::delay, 1, 40, 0.0f),
                  c (ids::feedback, -75, 75, 0.0f), c (ids::spread, 0, 100, 0.0f), c (ids::mix, 30, 100, 0.0f),
                  c (ids::drift, 0, 100, 0.0f), c (ids::color, 0, 100, 0.0f), c (ids::phase, 0, 180, 0.0f),
                  c (ids::highCut, 2000, 20000, 0.0f), c (ids::lowCut, 20, 600, 0.0f) },
                safety, gain });
            return v;
        }();
        return profiles;
    }

    inline int findProfile (const std::string& id)
    {
        const auto& p = randomizationProfiles();
        for (size_t i = 0; i < p.size(); ++i) if (p[i].id == id) return (int) i;
        return -1;
    }
}
