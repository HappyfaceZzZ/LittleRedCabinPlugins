#pragma once

// Header bar of a standalone Little Red Cabin effect plugin:
//   [cabin] LITTLE RED CABIN | < PRESET NAME * > | undo redo | A B | [dice | PROFILE v] | gear
// Inside FLORA the shared wrapper provides these global controls instead, so the
// effect editor itself never contains them.
// The header knows nothing about a specific effect: everything goes through Model.

#include "Controls.h"
#include "RandomizeControl.h"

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

    private:
        static constexpr int brandWidth = 118;   // wordmark at 50 px height + air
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
        juce::Rectangle<int> presetArea;
        std::vector<int> dividers;
        juce::String shownName;
        bool shownModified = false;
    };
}
