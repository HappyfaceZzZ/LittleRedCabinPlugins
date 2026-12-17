#pragma once

// Compact Chorus module for the FLORA signal-flow canvas: drag handle, title,
// active switch, small live visualization, a large Depth macro knob, Mix, the
// current algorithm (click to cycle), a randomize lock for the whole module and an
// expand button. It binds to the same parameters as the expanded editor, so both
// always show the same state. It renders and works without FLORA.
//
// Logical size 240 x 360 (the card); the canvas leaves whitespace around it for
// the signal-flow lines.

#include "ChorusVisualizer.h"
#include "../../Shared/UI/RotaryKnob.h"
#include "../../Shared/UI/Controls.h"
#include "../../Shared/UI/Motifs.h"

namespace lrc::chorus
{
    class ChorusCompactEditor : public juce::Component, private juce::Timer
    {
    public:
        static constexpr int logicalWidth = 240, logicalHeight = 360;

        ChorusCompactEditor (const ui::EffectUiContext& ctx, const VisualState& visuals);
        ~ChorusCompactEditor() override;

        std::function<void()> onExpand;
        // Called while the drag handle is dragged (FLORA moves the module)
        std::function<void (const juce::MouseEvent&)> onHandleDrag;

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;

        ui::RotaryKnob& getDepthKnob() { return depth; }
        ui::RotaryKnob& getMixKnob()   { return mix; }
        ChorusVisualizer& getVisualizer() { return visualizer; }
        void cycleAlgorithm();

    private:
        void timerCallback() override;

        const ui::EffectUiContext& ctx;
        ChorusVisualizer visualizer;
        ui::ToggleSwitch active;
        ui::RotaryKnob depth, mix;
        ui::IconButton lock { "Lock this module when randomizing", ui::icons::Icon::lockOpen };
        ui::IconButton expand { "Open the full editor", ui::icons::Icon::chevronDown };
        ui::motifs::MotifEmblem emblem;
        juce::Rectangle<int> handleArea, titleArea, algoArea, plateArea;
        juce::String shownAlgorithm;
    };
}
