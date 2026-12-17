#pragma once

// Delay sound characters for the shared randomization engine. Pure data: every
// profile is a table of musical ranges, dependencies and gain rules. The profile ids
// match Chorus's, so a FLORA chain randomizer can apply one character to a chain.
// Sync, Division and Freeze are never randomized (timing and performance choices).
// Shift only ever lands on musical intervals (octaves, fifths, fourths), and only in
// the profiles where a pitched loop belongs.

#include "DelayParameters.h"
#include "../../Shared/Randomization/RandomizationEngine.h"

namespace lrc::delay
{
    inline const std::vector<random::RandomizationProfile>& randomizationProfiles()
    {
        using random::ParameterConstraint;
        using random::Dependency;
        using random::GainRule;
        using W = Dependency::When;

        static const std::vector<random::RandomizationProfile> profiles = []
        {
            // Rules shared by every profile: long times and high feedback keep the mix
            // modest, very long times keep the feedback in check, and the output comes
            // down a little as feedback and drive add energy.
            const std::vector<Dependency> safety {
                { ids::feedback, W::above, 80.0f,  ids::mix, 0.0f, 45.0f },
                { ids::time,     W::above, 900.0f, ids::feedback, 0.0f, 75.0f },
                { ids::drive,    W::above, 70.0f,  ids::feedback, 0.0f, 70.0f },
            };
            const std::vector<GainRule> gain {
                { ids::output, { { ids::feedback, -0.0003f, 2.0f }, { ids::drive, -0.012f, 1.0f } }, -6.0f, 0.0f },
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
            auto algo = [pick] (std::vector<int> choices, std::vector<float> weights) { return pick (ids::algorithm, std::move (choices), std::move (weights)); };

            std::vector<random::RandomizationProfile> v;
            v.push_back ({ "subtle", "Subtle", "Few, quiet repeats that sit behind the source.",
                { algo ({ 0, 1 }, { 0.5f, 0.5f }),
                  c (ids::time, 80, 450), c (ids::feedback, 5, 30), c (ids::tone, -40, 0), c (ids::mod, 0, 25),
                  c (ids::width, 30, 70), c (ids::mix, 10, 24), c (ids::lowCut, 100, 300), c (ids::drive, 0, 25) },
                safety, gain });
            v.push_back ({ "warm", "Warm", "Tape repeats, darker loop, gentle saturation.",
                { algo ({ 0 }, { 1 }),
                  c (ids::time, 150, 700), c (ids::feedback, 25, 60), c (ids::tone, -55, -15), c (ids::mod, 15, 45),
                  c (ids::width, 35, 70), c (ids::mix, 20, 38), c (ids::highCut, 4000, 9000), c (ids::drive, 20, 55),
                  c (ids::lowCut, 60, 180) },
                safety, gain });
            v.push_back ({ "lush", "Lush", "Diffused, modulated and wide.",
                { algo ({ 2, 1 }, { 0.7f, 0.3f }),
                  c (ids::time, 250, 800), c (ids::feedback, 40, 70), c (ids::tone, -30, 10), c (ids::mod, 30, 65),
                  c (ids::width, 60, 95), c (ids::mix, 25, 42), c (ids::diffusion, 50, 90), c (ids::lowCut, 100, 300) },
                safety, gain });
            v.push_back ({ "vintage", "Vintage", "Tape echo with wow, flutter and a narrow band.",
                { algo ({ 0 }, { 1 }),
                  c (ids::time, 120, 600), c (ids::feedback, 30, 70), c (ids::tone, -60, -20), c (ids::mod, 35, 75),
                  c (ids::width, 10, 55), c (ids::mix, 22, 40), c (ids::highCut, 3000, 7000), c (ids::lowCut, 120, 400),
                  c (ids::drive, 35, 75), c (ids::lofi, 0, 35, 0.6f) },
                safety, gain });
            v.push_back ({ "wide", "Wide", "Stereo and ping-pong repeats with a left/right offset.",
                { algo ({ 1, 0 }, { 0.7f, 0.3f }),
                  c (ids::time, 150, 600), c (ids::feedback, 25, 55), c (ids::tone, -25, 5), c (ids::mod, 5, 30),
                  c (ids::width, 70, 100, 0.5f, 100.0f), c (ids::offset, -25, 25, 0.3f), c (ids::mix, 20, 38),
                  c (ids::lowCut, 120, 300), pick (ids::msMode, { 0, 2 }, { 2.0f, 1.0f }) },
                safety, gain });
            v.push_back ({ "dreamy", "Dreamy", "Long, washed-out repeats that bloom when you stop.",
                { algo ({ 2, 0 }, { 0.65f, 0.35f }),
                  c (ids::time, 450, 1400), c (ids::feedback, 50, 80), c (ids::tone, -45, 0), c (ids::mod, 30, 70),
                  c (ids::width, 65, 100), c (ids::mix, 28, 48), c (ids::diffusion, 60, 100), c (ids::duck, 0, 50),
                  c (ids::lowCut, 120, 400), pick (ids::shift, { 0, 12 }, { 3.0f, 1.0f }) },
                safety, gain });
            v.push_back ({ "experimental", "Experimental", "Anything goes, still stable.",
                { algo ({ 0, 1, 2 }, { 1, 1, 1 }),
                  c (ids::time, 10, 2000, 0.0f), c (ids::feedback, 0, 95, 0.0f), c (ids::tone, -100, 100, 0.0f),
                  c (ids::mod, 0, 100, 0.0f), c (ids::width, 0, 100, 0.0f), c (ids::mix, 20, 70, 0.0f),
                  c (ids::offset, -50, 50, 0.0f), c (ids::drive, 0, 100, 0.0f), c (ids::diffusion, 0, 100, 0.0f),
                  c (ids::lowCut, 20, 800, 0.0f), c (ids::highCut, 2000, 20000, 0.0f), c (ids::duck, 0, 80, 0.0f),
                  c (ids::lofi, 0, 80, 0.0f), pick (ids::shift, { 0, 12, -12, 7, -7, 5, -5 }, { 3, 1, 1, 1, 1, 0.5f, 0.5f }),
                  pick (ids::msMode, { 0, 1, 2 }, { 2, 1, 1 }) },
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
