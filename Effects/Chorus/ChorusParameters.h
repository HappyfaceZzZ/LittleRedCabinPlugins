#pragma once

// Chorus parameter set. The ids are the persistent identity of each control (host
// automation, presets, saved projects): never rename or reuse one. New parameters
// are appended; the order here is only the display/registration order.

#include "../../Shared/Parameters/CommonParameters.h"
#include "../../Shared/Parameters/ParameterRegistry.h"

namespace lrc::chorus
{
    enum class Algorithm { classic = 0, ensemble = 1, dimension = 2 };
    inline constexpr int numAlgorithms = 3;

    namespace ids
    {
        inline constexpr const char* algorithm = "algorithm";
        inline constexpr const char* rate      = "rate";
        inline constexpr const char* depth     = "depth";
        inline constexpr const char* delay     = "delay";
        inline constexpr const char* feedback  = "feedback";
        inline constexpr const char* spread    = "spread";
        inline constexpr const char* mix       = "mix";
        inline constexpr const char* lowCut    = "lowCut";
        inline constexpr const char* highCut   = "highCut";
        inline constexpr const char* drift     = "drift";
        inline constexpr const char* phase     = "phase";
        inline constexpr const char* color     = "color";
        inline constexpr const char* sync      = "sync";
        inline constexpr const char* division  = "division";
        inline constexpr const char* output    = "output";
        inline constexpr const char* bypass    = "bypass";
        // Shared by all effects (Shared/Parameters/CommonParameters.h)
        using namespace params::common::ids;
    }

    // Registry index of each parameter (matches the order in registry()).
    enum Index : int
    {
        pAlgorithm, pRate, pDepth, pDelay, pFeedback, pSpread, pMix,
        pLowCut, pHighCut, pDrift, pPhase, pColor, pSync, pDivision, pOutput,
        pBandOn, pBandLow, pBandHigh, pBandSolo, pAutoGain, pBypass,
        numParameters
    };

    // Tempo divisions: name and length of one LFO cycle in quarter notes.
    struct Division { const char* name; double quarters; };
    inline constexpr Division divisions[] = {
        { "8 bars", 32.0 }, { "4 bars", 16.0 }, { "2 bars", 8.0 }, { "1 bar", 4.0 },
        { "1/2 D", 3.0 }, { "1/2", 2.0 }, { "1/2 T", 4.0 / 3.0 },
        { "1/4 D", 1.5 }, { "1/4", 1.0 }, { "1/4 T", 2.0 / 3.0 },
        { "1/8 D", 0.75 }, { "1/8", 0.5 }, { "1/8 T", 1.0 / 3.0 }, { "1/16", 0.25 },
    };
    inline constexpr int numDivisions = (int) (sizeof (divisions) / sizeof (divisions[0]));

    inline const params::ParameterRegistry& registry()
    {
        using params::ParameterDefinition;
        using params::Unit;
        using params::Scale;

        static const params::ParameterRegistry r = []
        {
            std::vector<ParameterDefinition> d;
            auto add = [&] (ParameterDefinition def) { d.push_back (std::move (def)); };

            ParameterDefinition a; a.id = ids::algorithm; a.name = "Algorithm"; a.unit = Unit::choice;
            a.minValue = 0; a.maxValue = 2; a.defaultValue = 0; a.choices = { "Classic", "Ensemble", "Dimension" };
            a.description = "Classic: warm 3-voice chorus. Ensemble: lush 6-voice chorus. Dimension: subtle, mono-safe widening.";
            add (a);

            add ({ ids::rate, "Rate", Unit::hertz, 0.05f, 8.0f, 0.78f, Scale::logarithmic, 0, {},
                   "Base modulation speed. Slow rates sound smooth and wide, fast rates add vibrato." });
            add ({ ids::depth, "Depth", Unit::percent, 0.0f, 100.0f, 42.0f, Scale::linear, 0, {},
                   "Modulation amount. Pitch movement is limited so faster rates stay musical." });
            add ({ ids::delay, "Delay", Unit::milliseconds, 1.0f, 40.0f, 14.0f, Scale::logarithmic, 0, {},
                   "Centre delay of the voices. Short = flanger-like shimmer, long = doubling." });
            add ({ ids::feedback, "Feedback", Unit::percent, -75.0f, 75.0f, 12.0f, Scale::linear, 0, {},
                   "Feeds the chorus back into itself. Negative values give a hollow colour." });
            add ({ ids::spread, "Spread", Unit::percent, 0.0f, 100.0f, 85.0f, Scale::linear, 0, {},
                   "Stereo width: voice positions and the phase offset between left and right." });
            add ({ ids::mix, "Mix", Unit::percent, 0.0f, 100.0f, 35.0f, Scale::linear, 0, {},
                   "Dry/wet balance (equal-power). 0% is the untouched input." });

            ParameterDefinition p;
            p = { ids::lowCut, "Low Cut", Unit::hertz, 20.0f, 1000.0f, 60.0f, Scale::logarithmic, 0, {},
                  "High-pass filter on the wet signal. Keeps the low end clean and centred." };
            p.advanced = true; add (p);
            p = { ids::highCut, "High Cut", Unit::hertz, 1000.0f, 20000.0f, 16000.0f, Scale::logarithmic, 0, {},
                  "Low-pass filter on the wet signal. Lower it for a darker, vintage chorus." };
            p.advanced = true; add (p);
            p = { ids::drift, "Drift", Unit::percent, 0.0f, 100.0f, 25.0f, Scale::linear, 0, {},
                  "Slow random variation of each voice's rate and delay (Classic and Ensemble)." };
            p.advanced = true; add (p);
            p = { ids::phase, "Phase", Unit::degrees, 0.0f, 180.0f, 90.0f, Scale::linear, 1.0f, {},
                  "Largest left/right modulation phase offset, reached at full Spread (Classic and Ensemble)." };
            p.advanced = true; add (p);
            p = { ids::color, "Color", Unit::percent, 0.0f, 100.0f, 20.0f, Scale::linear, 0, {},
                  "Analog-style colour: gentle saturation in the delay path. 0% is clean." };
            p.advanced = true; add (p);

            ParameterDefinition s; s.id = ids::sync; s.name = "Sync"; s.unit = Unit::toggle;
            s.minValue = 0; s.maxValue = 1; s.defaultValue = 0; s.advanced = true;
            s.description = "Lock the rate to the host tempo.";
            add (s);

            ParameterDefinition dv; dv.id = ids::division; dv.name = "Division"; dv.unit = Unit::choice;
            dv.minValue = 0; dv.maxValue = (float) (numDivisions - 1); dv.defaultValue = 3; dv.advanced = true;
            for (auto& x : divisions) dv.choices.push_back (x.name);
            dv.description = "Length of one modulation cycle when Sync is on.";
            add (dv);

            p = { ids::output, "Output", Unit::decibels, -12.0f, 12.0f, 0.0f, Scale::linear, 0.1f, {},
                  "Output level after the mix." };
            add (p);

            params::common::addFocusBand (d);
            params::common::addAutoGain (d);

            ParameterDefinition b; b.id = ids::bypass; b.name = "Bypass"; b.unit = Unit::toggle;
            b.minValue = 0; b.maxValue = 1; b.defaultValue = 0; b.description = "Click-free bypass.";
            add (b);
            return params::ParameterRegistry (std::move (d));
        }();
        return r;
    }

    // Which controls matter for an algorithm (the UI disables the others).
    inline bool isRelevant (int paramIndex, Algorithm a) noexcept
    {
        if (a == Algorithm::dimension && (paramIndex == pDrift || paramIndex == pPhase)) return false;
        return true;
    }
}
