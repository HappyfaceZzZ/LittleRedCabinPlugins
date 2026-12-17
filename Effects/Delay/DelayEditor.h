#pragma once

// Expanded Delay editor: the effect body only (the mode column on the left with the
// name, active switch, a picture per algorithm, the algorithm lock and the Freeze
// switch; on the right the display with its ECHOES / FILTER tabs, the six main knobs
// and the expandable advanced row). Global controls (presets, undo, A/B, randomize,
// metering) belong to the host around it: the standalone plugin's header/footer
// today, the FLORA wrapper later.
//
// With Sync on, the Time knob becomes a note-value knob (same place, same label).
//
// Logical size 1200 x 480; the host scales it.

#include "DelayVisualizer.h"
#include "LoopFilterView.h"
#include "DelayPictures.h"
#include "../../Shared/UI/RotaryKnob.h"
#include "../../Shared/UI/Controls.h"
#include "../../Shared/UI/FocusBandStrip.h"
#include "../../Shared/UI/EffectEditorBody.h"
#include "../../Shared/UI/Motifs.h"
#include "../../Shared/UI/ModeColumn.h"

namespace lrc::delay
{
    class DelayEditor : public ui::EffectEditorBody, private juce::Timer
    {
    public:
        static constexpr int logicalWidth = 1200, logicalHeight = 480;

        DelayEditor (const ui::EffectUiContext& ctx, const VisualState& visuals);
        ~DelayEditor() override;

        void setAdvancedOpen (bool open) override;
        bool isAdvancedOpen() const noexcept override { return advancedOpen; }
        // Optional "< CHAIN" back button (FLORA)
        void setBackAction (std::function<void()> f);

        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;

        // Access for tests and screenshots
        ui::RotaryKnob& getKnob (const std::string& id);
        DelayVisualizer& getVisualizer() { return visualizer; }
        LoopFilterView& getFilterView() { return filterView; }
        ui::SegmentedControl& getMsControl() { return msControl; }
        // The display's tab: false = ECHOES, true = FILTER (UI state, not a parameter)
        void showFilterTab (bool filter);
        bool isFilterTabShown() const noexcept { return filterShown; }
        ui::FocusBandStrip& getBandStrip() { return band; }
        ui::ToggleSwitch& getSyncSwitch() { return sync; }
        ui::ToggleSwitch& getFreezeSwitch() { return freeze; }
        ui::ModeColumn& getModeColumn() { return column; }
        void refreshStates();

    private:
        void timerCallback() override { refreshStates(); }

        const ui::EffectUiContext& ctx;
        // ECHOES / FILTER switch drawn over the display's top-left corner
        struct DisplayTabs : public juce::Component
        {
            std::function<void (bool)> onSelect;
            bool filter = false;
            int hover = -1;
            juce::Rectangle<float> tab (int i) const;
            void paint (juce::Graphics&) override;
            void mouseMove (const juce::MouseEvent&) override;
            void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
            void mouseUp (const juce::MouseEvent&) override;
        };

        DelayVisualizer visualizer;
        LoopFilterView filterView;
        DisplayTabs tabs;
        bool filterShown = false;
        ui::SegmentedControl msControl;
        ui::ModeColumn column;
        juce::Rectangle<int> plateArea;
        ui::ToggleSwitch active;
        ui::IconButton algorithmLock { "Lock the algorithm when randomizing", ui::icons::Icon::lockOpen };
        ui::IconButton back { "Back to the chain", ui::icons::Icon::chevronLeft };
        std::vector<std::unique_ptr<ui::RotaryKnob>> mainKnobs, advancedKnobs;
        ui::RotaryKnob division;   // takes the Time knob's place while synced
        ui::ToggleSwitch sync, freeze;
        ui::FocusBandStrip band;
        bool advancedOpen = false, hasBack = false;
        juce::Rectangle<int> syncLabel, freezeLabel, advancedArea;
    };
}
