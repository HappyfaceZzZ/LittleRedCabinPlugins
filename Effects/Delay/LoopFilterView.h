#pragma once

// The loop filter display (the FILTER tab of the Eko display): what one pass through
// the feedback loop does to the sound, and what the next passes do (each repeat goes
// through the filters again, so the 2nd, 3rd and 4th curves are fainter multiples).
//
// The curve is loopFilterResponseDb() - the same filters the DSP runs, pre-warped at
// the current sample rate (a DSP test checks it against measured repeats).
//
// Three handles edit the parameters directly (one undo step per drag):
//   LOW CUT   drag left / right
//   HIGH CUT  drag left / right
//   TONE      the point between them: drag up (brighter) / down (darker)
// Shift drags finely, a double-click resets the handle's parameter.

#include "DelayProcessor.h"
#include "../../Shared/UI/Theme.h"
#include "../../Shared/UI/EffectUiContext.h"

namespace lrc::delay
{
    class LoopFilterView : public juce::Component, public juce::TooltipClient
    {
    public:
        LoopFilterView (const ui::EffectUiContext& ctx, const VisualState& state);

        enum class Handle { none, lowCut, highCut, tone };

        void paint (juce::Graphics&) override;
        void resized() override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        juce::String getTooltip() override;

        // Geometry (also for tests)
        float xForHz (float hz) const noexcept;
        float hzForX (float x) const noexcept;
        float yForDb (float db) const noexcept;
        juce::Point<float> handlePosition (Handle) const;
        Handle hitTest (juce::Point<float>) const;
        juce::Rectangle<float> getPlotArea() const noexcept { return plot; }

    private:
        float responseDb (float hz) const;
        float toneHandleHz() const;
        juce::ParameterAttachment& attachmentFor (Handle);
        const char* idFor (Handle) const;

        const ui::EffectUiContext& ctx;
        const VisualState& state;
        juce::ParameterAttachment lowAttachment, highAttachment, toneAttachment, algorithmAttachment;
        juce::Rectangle<float> plot;
        Handle hover = Handle::none, drag = Handle::none;
        juce::Point<float> dragStart;
        float dragStartValue = 0.0f;

        static constexpr float minHz = 20.0f, maxHz = 20000.0f, topDb = 3.0f, bottomDb = -30.0f;
        static constexpr float tonePercentPerPixel = 1.0f;
    };
}
