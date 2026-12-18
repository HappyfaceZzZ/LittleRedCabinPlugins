#pragma once

// Expanded Reverb (Norrsken) editor: the effect body only (the mode column on the left
// with the name, active switch, a picture per mode, the mode lock and the FREEZE
// switch; on the right the tail display, the band strip, the five main knobs and the
// expandable advanced row). Global controls (presets, undo, A/B, randomize, metering)
// belong to the host around it: the standalone plugin's header/footer today, the FLORA
// wrapper later.
//
// Logical size 1200 x 480; the host scales it.

#include "ReverbVisualizer.h"
#include "ReverbPictures.h"
#include "../../Shared/UI/RotaryKnob.h"
#include "../../Shared/UI/Controls.h"
#include "../../Shared/UI/FocusBandStrip.h"
#include "../../Shared/UI/EffectEditorBody.h"
#include "../../Shared/UI/Motifs.h"
#include "../../Shared/UI/ModeColumn.h"

namespace lrc::reverb
{
    class ReverbEditor : public ui::EffectEditorBody, private juce::Timer
    {
    public:
        static constexpr int logicalWidth = 1200, logicalHeight = 480;

        ReverbEditor (const ui::EffectUiContext& ctx, const VisualState& visuals);
        ~ReverbEditor() override;

        void setAdvancedOpen (bool open) override;
        bool isAdvancedOpen() const noexcept override { return advancedOpen; }
        // Optional "< CHAIN" back button (FLORA)
        void setBackAction (std::function<void()> f);

        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;

        // Access for tests and screenshots
        ui::RotaryKnob& getKnob (const std::string& id);
        ReverbVisualizer& getVisualizer() { return visualizer; }
        ui::FocusBandStrip& getBandStrip() { return band; }
        ui::ModeColumn& getModeColumn() { return column; }
        ui::ToggleSwitch& getFreezeSwitch() { return freeze; }
        void refreshStates();

    private:
        void timerCallback() override { refreshStates(); }

        const ui::EffectUiContext& ctx;
        ReverbVisualizer visualizer;
        ui::ModeColumn column;
        juce::Rectangle<int> plateArea, advancedArea, freezeLabel;
        ui::ToggleSwitch active, freeze;
        ui::IconButton modeLock { "Lock the mode when randomizing", ui::icons::Icon::lockOpen };
        ui::IconButton back { "Back to the chain", ui::icons::Icon::chevronLeft };
        std::vector<std::unique_ptr<ui::RotaryKnob>> mainKnobs, advancedKnobs;
        ui::FocusBandStrip band;
        bool advancedOpen = false, hasBack = false;
    };
}
