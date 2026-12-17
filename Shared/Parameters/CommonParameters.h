#pragma once

// Parameters every Little Red Cabin effect shares: the focus band (process only a
// frequency range, the rest passes untouched) and auto gain (keeps the output level
// matched to the input). Effects append these to their own registry so ids, ranges
// and behaviour are identical across all plugins and FLORA.

#include "ParameterDefinition.h"
#include <vector>

namespace lrc::params::common
{
    namespace ids
    {
        inline constexpr const char* bandOn   = "bandOn";
        inline constexpr const char* bandLow  = "bandLow";
        inline constexpr const char* bandHigh = "bandHigh";
        inline constexpr const char* bandSolo = "bandSolo";
        inline constexpr const char* autoGain = "autoGain";
        inline constexpr const char* delta    = "delta";
    }

    // Ranges shared by the DSP (FocusBand) and the UI (FocusBandStrip)
    inline constexpr float bandMinHz = 20.0f, bandMaxHz = 20000.0f;
    // The high edge is always at least this ratio above the low edge (about 1/3 octave).
    inline constexpr float bandMinRatio = 1.26f;

    inline ParameterDefinition toggle (const char* id, const char* name, bool def, const char* description)
    {
        ParameterDefinition p;
        p.id = id; p.name = name; p.unit = Unit::toggle;
        p.minValue = 0; p.maxValue = 1; p.defaultValue = def ? 1.0f : 0.0f;
        p.description = description;
        return p;
    }

    inline void addFocusBand (std::vector<ParameterDefinition>& d)
    {
        d.push_back (toggle (ids::bandOn, "Band", false,
                             "Process only the focus band; frequencies outside it pass untouched."));
        d.push_back ({ ids::bandLow, "Band Low", Unit::hertz, bandMinHz, 10000.0f, 200.0f, Scale::logarithmic, 0, {},
                       "Lower edge of the focus band (24 dB/oct Linkwitz-Riley)." });
        d.push_back ({ ids::bandHigh, "Band High", Unit::hertz, 100.0f, bandMaxHz, 5000.0f, Scale::logarithmic, 0, {},
                       "Upper edge of the focus band (24 dB/oct Linkwitz-Riley)." });
        d.push_back (toggle (ids::bandSolo, "Band Solo", false,
                             "Listen to the processed band alone (a listening aid; not saved in presets)."));
    }

    // Delta: hear only what the effect changes (output minus input). A listening aid,
    // like band solo: never in presets, never randomized. Added in a later version, so
    // it is appended at the end of each registry with host parameter version 2.
    inline void addDelta (std::vector<ParameterDefinition>& d)
    {
        auto p = toggle (ids::delta, "Delta", false,
                         "Hear only what the effect adds or changes: the output minus the input. "
                         "A listening aid; not saved in presets.");
        p.versionHint = 2;
        d.push_back (p);
    }

    inline void addAutoGain (std::vector<ParameterDefinition>& d)
    {
        d.push_back (toggle (ids::autoGain, "Auto Gain", true,
                             "Keeps the output as loud as the input, so you hear the effect and not a level change."));
    }
}
