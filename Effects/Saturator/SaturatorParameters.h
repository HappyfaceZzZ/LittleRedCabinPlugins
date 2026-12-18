#pragma once

// Saturator parameter set (product name Brasa; code names stay "Saturator"). The ids
// are the persistent identity of each control (host automation, presets, saved
// projects): never rename or reuse one. New parameters are appended; the order here is
// only the display/registration order.

#include "../../Shared/Parameters/CommonParameters.h"
#include "../../Shared/Parameters/ParameterRegistry.h"

namespace lrc::saturator
{
    enum class SatType { tape = 0, tube = 1, iron = 2, clip = 3, phone = 4, saw = 5 };
    inline constexpr int numTypes = 6;

    namespace ids
    {
        inline constexpr const char* type     = "type";
        inline constexpr const char* drive    = "drive";
        inline constexpr const char* tone     = "tone";
        inline constexpr const char* dynamics = "dynamics";
        inline constexpr const char* mix      = "mix";
        inline constexpr const char* lowCut   = "lowCut";
        inline constexpr const char* highCut  = "highCut";
        inline constexpr const char* bias     = "bias";
        inline constexpr const char* output   = "output";
        inline constexpr const char* bypass   = "bypass";
        // Shared by all effects (Shared/Parameters/CommonParameters.h)
        using namespace params::common::ids;
    }

    // Registry index of each parameter (matches the order in registry()).
    enum Index : int
    {
        pType, pDrive, pTone, pDynamics, pMix, pLowCut, pHighCut, pBias,
        pOutput, pBandOn, pBandLow, pBandHigh, pBandSolo, pAutoGain, pBypass, pDelta,
        numParameters
    };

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

            ParameterDefinition t; t.id = ids::type; t.name = "Type"; t.unit = Unit::choice;
            t.minValue = 0; t.maxValue = (float) (numTypes - 1); t.defaultValue = 1;
            t.choices = { "Tape", "Tube", "Iron", "Clip", "Phone", "Saw" };
            t.description = "Tape: soft and round, tames the top. Tube: warm even harmonics that breathe after loud parts. "
                            "Iron: a transformer, the low end saturates first. Clip: straight clipping that holds back the peaks. "
                            "Phone: a 1960s desk phone, narrow and gritty. Saw: chainsaw fuzz, loud lows and highs.";
            add (t);

            add ({ ids::drive, "Drive", Unit::percent, 0.0f, 100.0f, 35.0f, Scale::linear, 0, {},
                   "How hard the signal hits the saturation. The level is roughly compensated." });
            add ({ ids::tone, "Tone", Unit::percent, -100.0f, 100.0f, 0.0f, Scale::linear, 0, {},
                   "Tilt after the saturation: left darker, right brighter." });
            add ({ ids::dynamics, "Dynamics", Unit::percent, -100.0f, 100.0f, 0.0f, Scale::linear, 0, {},
                   "Right brings the transients back (the saturation keeps its colour but stops squashing). "
                   "Left squashes harder, for a dense, even sound." });
            add ({ ids::mix, "Mix", Unit::percent, 0.0f, 100.0f, 100.0f, Scale::linear, 0, {},
                   "Dry/wet balance. 0% is the untouched input." });

            advanced ({ ids::lowCut, "Low Cut", Unit::hertz, 20.0f, 1000.0f, 20.0f, Scale::logarithmic, 0, {},
                        "High-pass before the saturation: keeps the low end clean and tight. Off at 20 Hz." });
            advanced ({ ids::highCut, "High Cut", Unit::hertz, 1000.0f, 20000.0f, 20000.0f, Scale::logarithmic, 0, {},
                        "Low-pass after the saturation: softens fizz. Off at 20 kHz." });
            advanced ({ ids::bias, "Bias", Unit::percent, 0.0f, 100.0f, 0.0f, Scale::linear, 0, {},
                        "Pushes the curve off centre: more even harmonics, a fuller and warmer sound." });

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
