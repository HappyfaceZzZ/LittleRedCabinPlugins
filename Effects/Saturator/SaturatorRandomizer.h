#pragma once

// Saturator (Brasa) sound characters for the shared randomization engine. Pure data:
// every profile is a table of musical ranges, dependencies and gain rules. The profile
// ids match the other effects', so a FLORA chain randomizer can apply one character to
// a chain; the names say what each one means for saturation.

#include "SaturatorParameters.h"
#include "../../Shared/Randomization/RandomizationEngine.h"

namespace lrc::saturator
{
    inline const std::vector<random::RandomizationProfile>& randomizationProfiles()
    {
        using random::ParameterConstraint;
        using random::Dependency;
        using random::GainRule;
        using W = Dependency::When;

        static const std::vector<random::RandomizationProfile> profiles = []
        {
            // Rules shared by every profile: hard drive with a full mix keeps some of the
            // transients, and the output comes down a little as the drive goes up.
            const std::vector<Dependency> safety {
                { ids::drive, W::above, 85.0f, ids::dynamics, -60.0f, 100.0f },
            };
            const std::vector<GainRule> gain {
                { ids::output, { { ids::drive, -0.02f, 1.0f } }, -3.0f, 0.0f },
            };

            auto c = [] (const char* id, float lo, float hi, float bias = 0.4f, float centre = NAN)
            {
                ParameterConstraint p; p.id = id; p.minValue = lo; p.maxValue = hi; p.bias = bias; p.centre = centre;
                return p;
            };
            auto pick = [] (const char* id, std::vector<int> choices, std::vector<float> weights)
            {
                ParameterConstraint p; p.id = id; p.choices = std::move (choices); p.weights = std::move (weights);
                return p;
            };
            auto type = [pick] (std::vector<int> choices, std::vector<float> weights) { return pick (ids::type, std::move (choices), std::move (weights)); };

            std::vector<random::RandomizationProfile> v;
            v.push_back ({ "subtle", "Subtle", "A little colour you feel more than hear.",
                { type ({ 0, 1, 2 }, { 1, 1, 1 }),
                  c (ids::drive, 10, 40), c (ids::tone, -20, 10), c (ids::dynamics, 0, 40), c (ids::mix, 60, 100, 0.4f, 100.0f),
                  c (ids::bias, 0, 25) },
                safety, gain });
            v.push_back ({ "warm", "Warm", "Tube and tape warmth, a darker top.",
                { type ({ 1, 0, 2 }, { 0.5f, 0.3f, 0.2f }),
                  c (ids::drive, 30, 65), c (ids::tone, -45, 0), c (ids::dynamics, -10, 40), c (ids::mix, 70, 100, 0.4f, 100.0f),
                  c (ids::bias, 0, 50), c (ids::highCut, 9000, 20000, 0.4f, 20000.0f) },
                safety, gain });
            v.push_back ({ "lush", "Rich", "Thick harmonics and a dense, full body.",
                { type ({ 1, 0, 2 }, { 0.4f, 0.4f, 0.2f }),
                  c (ids::drive, 40, 75), c (ids::tone, -25, 15), c (ids::dynamics, -40, 20), c (ids::mix, 60, 100),
                  c (ids::bias, 10, 60) },
                safety, gain });
            v.push_back ({ "vintage", "Vintage", "Old tape, transformers and telephone lines.",
                { type ({ 0, 2, 4 }, { 0.4f, 0.35f, 0.25f }),
                  c (ids::drive, 30, 70), c (ids::tone, -50, -5), c (ids::dynamics, -30, 20), c (ids::mix, 60, 100),
                  c (ids::highCut, 5000, 14000), c (ids::lowCut, 20, 150, 0.6f, 20.0f) },
                safety, gain });
            v.push_back ({ "wide", "Bold", "Pushed hard and up front, with the punch kept.",
                { type ({ 3, 2, 1 }, { 0.45f, 0.3f, 0.25f }),
                  c (ids::drive, 50, 90), c (ids::tone, -10, 30), c (ids::dynamics, 20, 70), c (ids::mix, 50, 100) },
                safety, gain });
            v.push_back ({ "dreamy", "Soft", "Gentle, dark and blended in.",
                { type ({ 0, 1 }, { 0.6f, 0.4f }),
                  c (ids::drive, 20, 55), c (ids::tone, -60, -15), c (ids::dynamics, -20, 20), c (ids::mix, 35, 75),
                  c (ids::highCut, 4000, 12000) },
                safety, gain });
            v.push_back ({ "experimental", "Experimental", "Anything goes, still under control.",
                { type ({ 0, 1, 2, 3, 4, 5 }, { 1, 1, 1, 1, 1, 1 }),
                  c (ids::drive, 0, 100, 0.0f), c (ids::tone, -100, 100, 0.0f), c (ids::dynamics, -100, 100, 0.0f),
                  c (ids::mix, 20, 100, 0.0f), c (ids::bias, 0, 100, 0.0f), c (ids::lowCut, 20, 600, 0.0f),
                  c (ids::highCut, 2000, 20000, 0.0f) },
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
