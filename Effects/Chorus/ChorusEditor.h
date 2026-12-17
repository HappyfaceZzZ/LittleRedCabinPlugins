#pragma once

// Expanded Chorus editor: the effect body only (title bar with active switch, mode
// selector and algorithm lock, the visualization, the six main knobs and the
// expandable advanced row). Global controls (presets, undo, A/B, randomize,
// metering) belong to the host around it: the standalone plugin's header/footer
// today, the FLORA wrapper later.
//
// Logical size 1000 x 480; the host scales it.

#include "ChorusVisualizer.h"
#include "DimensionButtons.h"
#include "../../Shared/UI/RotaryKnob.h"
#include "../../Shared/UI/Controls.h"
#include "../../Shared/UI/FocusBandStrip.h"
#include "../../Shared/UI/EffectEditorBody.h"
#include "../../Shared/UI/Motifs.h"

namespace lrc::chorus
{
    class ChorusEditor : public ui::EffectEditorBody, private juce::Timer
    {
    public:
        static constexpr int logicalWidth = 1000, logicalHeight = 480;

        ChorusEditor (const ui::EffectUiContext& ctx, const VisualState& visuals);
        ~ChorusEditor() override;

        void setAdvancedOpen (bool open) override;
        bool isAdvancedOpen() const noexcept override { return advancedOpen; }
        // Optional "< CHAIN" back button (FLORA)
        void setBackAction (std::function<void()> f);

        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;

        // Access for tests and screenshots
        ui::RotaryKnob& getKnob (const std::string& id);
        ChorusVisualizer& getVisualizer() { return visualizer; }
        DimensionButtons& getDimensionButtons() { return dimensionButtons; }
        ui::FocusBandStrip& getBandStrip() { return band; }
        void refreshStates();

    private:
        void timerCallback() override { refreshStates(); }

        const ui::EffectUiContext& ctx;
        ChorusVisualizer visualizer;
        ui::ToggleSwitch active;
        ui::SegmentedControl modes;
        DimensionButtons dimensionButtons;
        ui::IconButton algorithmLock { "Lock the algorithm when randomizing", ui::icons::Icon::lockOpen };
        ui::IconButton back { "Back to the chain", ui::icons::Icon::chevronLeft };
        std::vector<std::unique_ptr<ui::RotaryKnob>> mainKnobs, advancedKnobs;
        ui::ToggleSwitch sync;
        ui::FocusBandStrip band;
        ui::motifs::MotifEmblem emblem;
        bool advancedOpen = false, hasBack = false;
        juce::Rectangle<int> titleArea, syncLabel, advancedArea, plateArea;
        int titleTextWidth = 0;   // KRUSNING in the headline font, measured in resized()
    };
}
