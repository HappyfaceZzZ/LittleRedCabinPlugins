#pragma once

// Reverb (Norrsken) sound characters for the shared randomization engine. Pure data:
// every profile is a table of musical ranges, dependencies and gain rules. The profile
// ids match the other effects', so a FLORA chain randomizer can apply one character to
// a chain; the names say what each one means for a reverb. Freeze is never randomized.

#include "ReverbParameters.h"
#include "../../Shared/Randomization/RandomizationEngine.h"

namespace lrc::reverb
{
    inline const std::vector<random::RandomizationProfile>& randomizationProfiles()
    {
        using random::ParameterConstraint;
        using random::Dependency;
        using random::GainRule;
        using W = Dependency::When;

        static const std::vector<random::RandomizationProfile> profiles = []
        {
            // Rules shared by every profile: very long tails stay out of the low end and
            // leave a little room for the dry sound; the output comes down as the mix goes up.
            const std::vector<Dependency> safety {
                { ids::decay, W::above, 15.0f, ids::lowCut, 120.0f, 1000.0f },
                { ids::decay, W::above, 15.0f, ids::mix, 0.0f, 70.0f },
            };
            const std::vector<GainRule> gain {
                { ids::output, { { ids::mix, -0.02f, 1.0f } }, -2.0f, 0.0f },
            };

            auto c = [] (const char* id, float lo, float hi, float bias = 0.4f, float centre = NAN)
            {
                ParameterConstraint p; p.id = id; p.minValue = lo; p.maxValue = hi; p.bias = bias; p.centre = centre;
                return p;
            };
            auto mode = [] (std::vector<int> choices, std::vector<float> weights)
            {
                ParameterConstraint p; p.id = ids::mode; p.choices = std::move (choices); p.weights = std::move (weights);
                return p;
            };

            std::vector<random::RandomizationProfile> v;
            v.push_back ({ "subtle", "Subtle", "A little space you feel more than hear.",
                { mode ({ 0, 1, 2, 3 }, { 1, 1, 1, 0.5f }),
                  c (ids::decay, 1.2f, 4.0f), c (ids::size, 30, 65), c (ids::glow, 15, 45), c (ids::air, -10, 40),
                  c (ids::mix, 12, 30), c (ids::preDelay, 10, 60), c (ids::lowCut, 80, 300) },
                safety, gain });
            v.push_back ({ "warm", "Warm", "Dark, soft tails that ring longest in the low end.",
                { mode ({ 1, 2, 3, 5 }, { 0.3f, 0.3f, 0.2f, 0.2f }),
                  c (ids::decay, 3.0f, 9.0f), c (ids::size, 50, 85), c (ids::glow, 30, 70), c (ids::air, -70, -10),
                  c (ids::mix, 25, 50), c (ids::preDelay, 0, 50), c (ids::lowCut, 40, 150) },
                safety, gain });
            v.push_back ({ "lush", "Lush", "Big, glittering and full of movement.",
                { mode ({ 0, 2, 3 }, { 0.5f, 0.3f, 0.2f }),
                  c (ids::decay, 5.0f, 14.0f), c (ids::size, 65, 100), c (ids::glow, 45, 90), c (ids::air, 10, 70),
                  c (ids::mix, 30, 55), c (ids::preDelay, 10, 60), c (ids::lowCut, 80, 250) },
                safety, gain });
            v.push_back ({ "vintage", "Vintage", "Tape echoes, old halls and slow swells.",
                { mode ({ 5, 4, 1 }, { 0.5f, 0.25f, 0.25f }),
                  c (ids::decay, 2.0f, 7.0f), c (ids::size, 35, 75), c (ids::glow, 30, 70), c (ids::air, -60, 0),
                  c (ids::mix, 25, 50), c (ids::lowCut, 100, 300) },
                safety, gain });
            v.push_back ({ "wide", "Wide", "Large, open spaces with air at the top.",
                { mode ({ 0, 2, 1 }, { 0.4f, 0.4f, 0.2f }),
                  c (ids::decay, 4.0f, 10.0f), c (ids::size, 75, 100), c (ids::glow, 30, 70), c (ids::air, 20, 80),
                  c (ids::mix, 30, 50), c (ids::preDelay, 20, 80), c (ids::lowCut, 100, 300) },
                safety, gain });
            v.push_back ({ "dreamy", "Dreamy", "Endless, slow and blooming in the gaps.",
                { mode ({ 1, 2, 3, 4, 0 }, { 0.3f, 0.25f, 0.15f, 0.15f, 0.15f }),
                  c (ids::decay, 8.0f, 25.0f), c (ids::size, 80, 100), c (ids::glow, 55, 95), c (ids::air, -30, 40),
                  c (ids::mix, 35, 60), c (ids::duck, 0, 50, 0.5f, 0.0f), c (ids::lowCut, 120, 400) },
                safety, gain });
            v.push_back ({ "experimental", "Experimental", "Anything goes, still under control.",
                { mode ({ 0, 1, 2, 3, 4, 5 }, { 1, 1, 1, 1, 1, 1 }),
                  c (ids::decay, minDecaySeconds, maxDecaySeconds, 0.0f), c (ids::size, 0, 100, 0.0f),
                  c (ids::glow, 0, 100, 0.0f), c (ids::air, -100, 100, 0.0f), c (ids::mix, 15, 100, 0.0f),
                  c (ids::preDelay, 0, 250, 0.0f), c (ids::lowCut, 20, 800, 0.0f), c (ids::duck, 0, 100, 0.0f) },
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
