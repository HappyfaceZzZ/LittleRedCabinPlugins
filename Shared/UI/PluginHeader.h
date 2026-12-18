#pragma once

// Header bar of a standalone Little Red Cabin effect plugin:
//   [logo] LITTLE RED CABIN | [emblem] < PRESET NAME * > | undo redo | A B | [dice | PROFILE v] | gear
// The emblem is the plugin's own (set with setEmblem); it breathes with the sound.
// Inside FLORA the shared wrapper provides these global controls instead, so the
// effect editor itself never contains them.
// The header knows nothing about a specific effect: everything goes through Model.

#include "Controls.h"
#include "RandomizeControl.h"
#include "Motifs.h"

namespace lrc::ui
{
    class PluginHeader : public juce::Component, private juce::Timer
    {
    public:
        struct Model
        {
            std::function<juce::String()> presetName;
            std::function<bool()> presetModified;
            std::function<void()> previousPreset, nextPreset;
            std::function<void (juce::Component& anchor)> showPresetMenu;
            std::function<void()> undo, redo;
            std::function<bool()> canUndo, canRedo;
            std::function<int()> abSlot;
            std::function<void (int)> selectAB;
            std::function<juce::StringArray()> profileNames, profileDescriptions;
            std::function<int()> profileIndex;
            std::function<void (int)> setProfile;
            std::function<float()> randomIntensity;
            std::function<void (float)> setRandomIntensity;
            std::function<void()> randomize;
            std::function<void (juce::Component& anchor)> showSettings;
        };

        explicit PluginHeader (Model model);
        ~PluginHeader() override;

        void paint (juce::Graphics&) override;
        void resized() override;
        void refresh();

        juce::Rectangle<int> getPresetBounds() const { return presetArea; }

        // The plugin's own emblem next to the logo (e.g. motifs::brasaEmblem), breathing
        // while `activity` (0..1) is above zero. Without one the slot stays empty.
        void setEmblem (motifs::MotifEmblem::Painter painter, std::function<float()> activity);
        bool hasEmblem() const { return emblem != nullptr; }
        juce::Rectangle<int> getEmblemBounds() const { return emblem != nullptr ? emblem->getBounds() : juce::Rectangle<int>(); }

    private:
        static constexpr int brandWidth = 100;      // logo at 46 px height + air
        static constexpr int emblemWidth = 54;      // emblem tile (150 x 100) at 36 px height
        void timerCallback() override { refresh(); }
        void mouseUp (const juce::MouseEvent&) override;

        Model model;
        IconButton prevButton { "Previous preset", icons::Icon::chevronLeft },
                   nextButton { "Next preset", icons::Icon::chevronRight },
                   undoButton { "Undo", icons::Icon::undo },
                   redoButton { "Redo", icons::Icon::redo },
                   settingsButton { "Settings", icons::Icon::gear };
        KeyButton aButton { "A" }, bButton { "B" };
        std::unique_ptr<RandomizeControl> randomizer;
        std::unique_ptr<motifs::MotifEmblem> emblem;
        juce::Rectangle<int> presetArea;
        std::vector<int> dividers;
        juce::String shownName;
        bool shownModified = false;
    };
}
