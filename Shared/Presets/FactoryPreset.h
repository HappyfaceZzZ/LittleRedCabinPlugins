#pragma once

// A factory preset as plain data (parameter values by id), shared by every effect's
// preset table, the standalone plugins and a future FLORA module browser. No JUCE.
// Parameters a preset does not list keep their defaults.

#include <utility>
#include <vector>

namespace lrc::presets
{
    struct FactoryPreset
    {
        const char* name;
        const char* category;
        const char* purpose;
        std::vector<std::pair<const char*, float>> values;
    };
}
