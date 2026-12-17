#pragma once

// Focus band control shared by all effects:
//
//   BAND (o)  [ 20   50   100  [=== 200 Hz - 5.0 kHz ===]  2k   5k   10k  20k ]  SOLO
//
// - drag an edge to move it, drag inside the band to move both edges (keeps the width)
// - click outside the band moves the nearest edge there
// - double-click an edge resets it, double-click inside resets both
// - mouse wheel moves the band; Shift = fine
// The band is dimmed while off; it can still be set up before switching it on.

#include "Controls.h"
#include "../Parameters/CommonParameters.h"

namespace lrc::ui
{
    class FocusBandStrip : public juce::Component, public juce::TooltipClient
    {
    public:
        FocusBandStrip (const EffectUiContext& ctx, juce::Colour accent);

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        juce::String getTooltip() override;

        // Track geometry (also for tests)
        float xForHz (float hz) const noexcept;
        float hzForX (float x) const noexcept;
        juce::Rectangle<float> getTrackArea() const noexcept { return track; }
        void setBand (float lowHz, float highHz);   // as one gesture

    private:
        enum class Drag { none, low, high, both };
        Drag hitTest (float x) const noexcept;
        float low() const;
        float high() const;
        void setEdge (juce::ParameterAttachment&, const char* id, float hz);

        const EffectUiContext& ctx;
        juce::Colour accent;
        ToggleSwitch enabled;
        juce::ParameterAttachment lowAttachment, highAttachment, soloAttachment;
        juce::Rectangle<float> track, soloArea, labelArea;
        Drag drag = Drag::none, hover = Drag::none;
        float dragStartLow = 0, dragStartHigh = 0, dragStartX = 0;
        bool soloOn = false, soloDown = false;
    };
}
