#pragma once

// Reverb parameter set (product name Norrsken; code names stay "Reverb"). The ids are
// the persistent identity of each control (host automation, presets, saved projects):
// never rename or reuse one. New parameters are appended; the order here is only the
// display/registration order.

#include "../../Shared/Parameters/CommonParameters.h"
#include "../../Shared/Parameters/ParameterRegistry.h"

namespace lrc::reverb
{
    enum class Mode { shimmer = 0, bloom = 1, cloud = 2, chorale = 3, swell = 4, echo = 5 };
    inline constexpr int numModes = 6;

    namespace ids
    {
        inline constexpr const char* mode     = "mode";
        inline constexpr const char* decay    = "decay";
        inline constexpr const char* size     = "size";
        inline constexpr const char* glow     = "glow";     // shown as "Aurora" (the id stays)
        inline constexpr const char* air      = "air";
        inline constexpr const char* mix      = "mix";
        inline constexpr const char* preDelay = "preDelay";
        inline constexpr const char* lowCut   = "lowCut";
        inline constexpr const char* duck     = "duck";
        inline constexpr const char* freeze   = "freeze";
        inline constexpr const char* output   = "output";
        inline constexpr const char* bypass   = "bypass";
        // Shared by all effects (Shared/Parameters/CommonParameters.h)
        using namespace params::common::ids;
    }

    // Registry index of each parameter (matches the order in registry()).
    enum Index : int
    {
        pMode, pDecay, pSize, pGlow, pAir, pMix, pPreDelay, pLowCut, pDuck, pFreeze,
        pOutput, pBandOn, pBandLow, pBandHigh, pBandSolo, pAutoGain, pBypass, pDelta,
        numParameters
    };

    inline constexpr float minDecaySeconds = 0.4f, maxDecaySeconds = 30.0f;

    inline const params::ParameterRegistry& registry()
    {
        using params::ParameterDefinition;
        using params::Unit;
        using params::Scale;

        static const params::ParameterRegistry r = []
        {
            std::vector<ParameterDefinition> d;
            auto add = [&] (ParameterDefinition def) { d.push_back (std::move (def)); };
            auto advanced = [&] (ParameterDefinition def) { def.advanced = true; d.push_back (std::move (def)); };

            ParameterDefinition m; m.id = ids::mode; m.name = "Mode"; m.unit = Unit::choice;
            m.minValue = 0; m.maxValue = (float) (numModes - 1); m.defaultValue = 0;
            m.choices = { "Shimmer", "Bloom", "Cloud", "Chorale", "Swell", "Echo" };
            m.description = "Shimmer: the tail climbs in octaves and glitters. Bloom: the reverb opens slowly after each note. "
                            "Cloud: a soft, endless haze. Chorale: a faint choir of vowels in the room. "
                            "Swell: notes fade in without their attack. Echo: tape echoes dissolving into space.";
            add (m);

            // Decay in seconds, shown as milliseconds would be odd: Unit::none with two decimals
            // reads "4.50"; the editor shows "4.5 s".
            add ({ ids::decay, "Decay", Unit::none, minDecaySeconds, maxDecaySeconds, 4.5f, Scale::logarithmic, 0, {},
                   "How long the tail rings (seconds, to -60 dB)." });
            add ({ ids::size, "Size", Unit::percent, 0.0f, 100.0f, 60.0f, Scale::linear, 0, {},
                   "From a small chamber to a space larger than any room." });
            add ({ ids::glow, "Aurora", Unit::percent, 0.0f, 100.0f, 50.0f, Scale::linear, 0, {},
                   "The magic of the mode: the glitter (Shimmer), how slowly it opens (Bloom), the haze (Cloud), "
                   "the choir (Chorale), the swell time (Swell), the echoes (Echo)." });
            add ({ ids::air, "Air", Unit::percent, -100.0f, 100.0f, 20.0f, Scale::linear, 0, {},
                   "Which part of the tail rings longest: right the top (airy, light low end), left the low end (warm, dark top)." });
            add ({ ids::mix, "Mix", Unit::percent, 0.0f, 100.0f, 35.0f, Scale::linear, 0, {},
                   "Dry/wet balance (equal-power). 0% is the untouched input." });

            advanced ({ ids::preDelay, "Pre-delay", Unit::milliseconds, 0.0f, 250.0f, 20.0f, Scale::linear, 0, {},
                        "Time before the reverb starts: keeps the attack of the dry sound clear." });
            advanced ({ ids::lowCut, "Low Cut", Unit::hertz, 20.0f, 1000.0f, 80.0f, Scale::logarithmic, 0, {},
                        "High-pass on the way into the reverb: keeps the tail out of the low end. Off at 20 Hz." });
            advanced ({ ids::duck, "Duck", Unit::percent, 0.0f, 100.0f, 0.0f, Scale::linear, 0, {},
                        "Turns the tail down while you play, so it blooms in the gaps." });
            ParameterDefinition f; f.id = ids::freeze; f.name = "Freeze"; f.unit = Unit::toggle;
            f.minValue = 0; f.maxValue = 1; f.defaultValue = 0;
            f.description = "Hold the tail: no new input, nothing decays, it keeps shimmering. "
                            "A performance switch, not saved in presets.";
            advanced (f);

            add ({ ids::output, "Output", Unit::decibels, -12.0f, 12.0f, 0.0f, Scale::linear, 0.1f, {},
                   "Output level after the mix." });

            params::common::addFocusBand (d);
            params::common::addAutoGain (d);

            ParameterDefinition b; b.id = ids::bypass; b.name = "Bypass"; b.unit = Unit::toggle;
            b.minValue = 0; b.maxValue = 1; b.defaultValue = 0; b.description = "Click-free bypass.";
            add (b);

            params::common::addDelta (d);
            return params::ParameterRegistry (std::move (d));
        }();
        return r;
    }
}
