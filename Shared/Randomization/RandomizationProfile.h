#pragma once

// Data that describes *musical* randomization for one sound character.
//
// A profile lists, per parameter, the range the character lives in (and how strongly
// values cluster around a sweet spot), plus dependencies between parameters and gain
// rules. The engine (RandomizationEngine.h) interprets this data; effects only supply
// tables, never conditional code. A future FLORA chain randomizer can combine the
// profiles of several effect types because they share this format.

#include <cmath>
#include <string>
#include <vector>

namespace lrc::random
{
    // Range a parameter may take in this profile, in plain units.
    struct ParameterConstraint
    {
        std::string id;
        float minValue = 0.0f, maxValue = 1.0f;
        // 0 = uniform over the range, 1 = strongly clustered around `centre`
        float bias = 0.0f;
        float centre = NAN;                    // NAN = middle of the range (normalised)
        // For choice parameters: the allowed choice indices and their weights. On a numeric
        // parameter: the only values it may take (e.g. musical intervals in semitones).
        std::vector<int> choices;
        std::vector<float> weights;
    };

    // "If <whenId> is above/below <threshold>, keep <targetId> inside [min, max]".
    // Applied after sampling, e.g. long delays + high feedback get less depth.
    struct Dependency
    {
        enum class When { above, below };
        std::string whenId;
        When when = When::above;
        float threshold = 0.0f;
        std::string targetId;
        float minValue = -1.0e9f, maxValue = 1.0e9f;
    };

    // Gain compensation: target (usually an output gain in dB) is set to
    //   sum( coefficient * |source|^exponent )
    // so randomized settings stay at a predictable loudness.
    struct GainTerm
    {
        std::string sourceId;
        float coefficient = 0.0f;
        float exponent = 1.0f;
    };
    struct GainRule
    {
        std::string targetId;
        std::vector<GainTerm> terms;
        float minValue = -12.0f, maxValue = 0.0f;
    };

    struct RandomizationProfile
    {
        std::string id;            // stable ("lush")
        std::string name;          // display ("Lush")
        std::string description;
        std::vector<ParameterConstraint> constraints;
        std::vector<Dependency> dependencies;
        std::vector<GainRule> gainRules;

        const ParameterConstraint* find (const std::string& paramId) const noexcept
        {
            for (auto& c : constraints) if (c.id == paramId) return &c;
            return nullptr;
        }
    };
}
