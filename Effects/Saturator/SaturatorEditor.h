#pragma once

// Expanded Saturator (Brasa) editor: the effect body only (the mode column on the left
// with the name, active switch, a picture per type and the type lock; on the right the
// CURVE / HARMONICS display, the band strip, the four main knobs and the expandable
// advanced row). Global controls (presets, undo, A/B, randomize, metering) belong to
// the host around it: the standalone plugin's header/footer today, the FLORA wrapper
// later.
//
// Logical size 1200 x 480; the host scales it.

#include "SaturatorVisualizer.h"
#include "SaturatorPictures.h"
#include "../../Shared/UI/RotaryKnob.h"
#include "../../Shared/UI/Controls.h"
#include "../../Shared/UI/FocusBandStrip.h"
#include "../../Shared/UI/EffectEditorBody.h"
#include "../../Shared/UI/Motifs.h"
#include "../../Shared/UI/ModeColumn.h"

namespace lrc::saturator
{
    class SaturatorEditor : public ui::EffectEditorBody, private juce::Timer
    {
    public:
        static constexpr int logicalWidth = 1200, logicalHeight = 480;

        SaturatorEditor (const ui::EffectUiContext& ctx, const VisualState& visuals);
        ~SaturatorEditor() override;

        void setAdvancedOpen (bool open) override;
        bool isAdvancedOpen() const noexcept override { return advancedOpen; }
        // Optional "< CHAIN" back button (FLORA)
        void setBackAction (std::function<void()> f);

        void paint (juce::Graphics&) override;
        void paintOverChildren (juce::Graphics&) override;
        void resized() override;

        // Access for tests and screenshots
        ui::RotaryKnob& getKnob (const std::string& id);
        SaturatorVisualizer& getVisualizer() { return visualizer; }
        ui::FocusBandStrip& getBandStrip() { return band; }
        ui::ModeColumn& getModeColumn() { return column; }
        void refreshStates();

    private:
        void timerCallback() override { refreshStates(); }

        const ui::EffectUiContext& ctx;
        SaturatorVisualizer visualizer;
        ui::ModeColumn column;
        juce::Rectangle<int> plateArea, advancedArea;
        ui::ToggleSwitch active;
        ui::IconButton typeLock { "Lock the type when randomizing", ui::icons::Icon::lockOpen };
        ui::IconButton back { "Back to the chain", ui::icons::Icon::chevronLeft };
        std::vector<std::unique_ptr<ui::RotaryKnob>> mainKnobs, advancedKnobs;
        ui::FocusBandStrip band;
        bool advancedOpen = false, hasBack = false;
    };
}
