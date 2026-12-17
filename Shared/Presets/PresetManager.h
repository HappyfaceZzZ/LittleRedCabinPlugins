#pragma once

// Preset management shared by all Little Red Cabin effects.
//
// - Factory presets come from the effect (plain data), user presets are files in
//   <user app data>/Little Red Cabin/<Effect>/Presets/*.lrcpreset.
// - File format: versioned XML. Unknown parameters are ignored, missing ones get
//   their defaults, so presets survive parameter-set changes.
// - "Modified" compares the live values with the values of the loaded preset.
// - Loading is one undoable step (when an UndoManager is given).
// Message thread only.

#include "../Parameters/CommonParameters.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Parameters/ParameterRegistry.h"
#include <map>
#include <optional>

namespace lrc::presets
{
    using ValueMap = std::map<std::string, float>;

    struct PresetData
    {
        juce::String name, category, description;
        bool isFactory = false;
        juce::File file;
        ValueMap values;
    };

    class PresetManager
    {
    public:
        static constexpr int formatVersion = 1;
        static constexpr const char* fileExtension = ".lrcpreset";

        PresetManager (juce::AudioProcessorValueTreeState& state, const params::ParameterRegistry& registry,
                       juce::String effectTypeId, int effectVersion, juce::File userDirectory,
                       // Monitoring/listening settings are not part of a sound:
                       // bypass, band solo and auto gain stay as the user set them.
                       std::vector<std::string> idsNotInPresets = { "bypass", params::common::ids::bandSolo,
                                                                    params::common::ids::autoGain });

        void setFactoryPresets (std::vector<PresetData> presets);
        void rescanUserPresets();

        int getNumPresets() const noexcept { return (int) presets.size(); }
        const PresetData& getPreset (int index) const { return presets[(size_t) index]; }
        int indexOf (const juce::String& name) const;

        int getCurrentIndex() const noexcept { return currentIndex; }
        juce::String getCurrentName() const { return currentName; }
        bool isModified() const;

        void loadPreset (int index);
        void loadNext();
        void loadPrevious();
        // Called after something else (randomize, A/B, host state) changed all values:
        // keeps the preset name but compares against the new values from now on only
        // if `adoptAsReference` (otherwise the preset just shows as modified).
        void markExternalChange (const juce::String& newName = {}, bool adoptAsReference = false);

        bool saveUserPreset (const juce::String& name, juce::String* error = nullptr);
        bool deleteUserPreset (int index);
        juce::File getUserDirectory() const { return userDir; }

        ValueMap captureCurrent() const;
        void applyValues (const ValueMap& values);

        // File format
        juce::String toXmlString (const PresetData& p) const;
        std::optional<PresetData> fromXmlString (const juce::String& xml) const;

        // Current preset (name + reference values) in the plugin state
        void writeState (juce::ValueTree& parent) const;
        void readState (const juce::ValueTree& parent);

        std::function<void()> onChange;

    private:
        juce::AudioProcessorValueTreeState& apvts;
        const params::ParameterRegistry& registry;
        juce::String typeId;
        int version;
        juce::File userDir;
        std::vector<std::string> excluded;
        std::vector<PresetData> factory, presets;
        int currentIndex = -1;
        juce::String currentName { "Default" };
        ValueMap reference;

        bool isExcluded (const std::string& id) const;
        ValueMap completed (const ValueMap& v) const;   // fills defaults for missing ids
        void changed() { if (onChange) onChange(); }
    };

    // Two snapshots for A/B comparison.
    class ABComparison
    {
    public:
        explicit ABComparison (PresetManager& pm) : presets (pm) {}
        int getActive() const noexcept { return active; }
        bool hasSnapshot (int slot) const { return ! slots[slot & 1].empty(); }
        // Stores the live values in the current slot and recalls the other one
        // (an empty slot starts as a copy of the current settings).
        void select (int slot);
        void copyActiveToOther() { slots[1 - active] = presets.captureCurrent(); }
        void writeState (juce::ValueTree& parent) const;
        void readState (const juce::ValueTree& parent);
    private:
        PresetManager& presets;
        ValueMap slots[2];
        int active = 0;
    };
}
