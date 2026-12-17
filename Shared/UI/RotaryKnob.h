#pragma once

// Flat rotary knob bound to a host parameter.
//
// Look: espresso disc, thin ivory pointer, accent arc that ends exactly at the
// pointer (from the centre for bipolar ranges), minimal calibration ticks, name and
// value in spaced capitals below.
//
// Interaction: vertical drag (Shift = fine), double-click or Ctrl/Cmd-click = reset,
// mouse wheel, click the value to type a number, right-click menu (enter value,
// reset, randomize lock), keyboard (arrows, Page Up/Down, Home/End, Enter = type,
// Delete = reset), screen-reader slider semantics, host automation gestures.

#include "Theme.h"
#include "EffectUiContext.h"

namespace lrc::ui
{
    class RotaryKnob : public juce::Component, public juce::TooltipClient
    {
    public:
        enum class Layout { below, stacked, none };   // name and value on one line below, on two lines, or none

        RotaryKnob (const EffectUiContext& context, const std::string& parameterId, juce::Colour accent);
        ~RotaryKnob() override;

        void setLayout (Layout l)                 { layout = l; repaint(); }
        void setAccent (juce::Colour c)           { accent = c; repaint(); }
        void setLabel (const juce::String& s)     { label = s; repaint(); }
        // Replaces the value text (e.g. "1/4" when the rate is tempo-synced).
        void setValueTextOverride (std::function<juce::String()> f) { valueOverride = std::move (f); repaint(); }
        void setLabelFontSize (float s)           { labelSize = s; repaint(); }

        const std::string& getParameterId() const noexcept { return paramId; }
        float getPlainValue() const noexcept { return plainValue; }
        juce::String getValueText() const;

        // Geometry of the disc inside the component (used by layouts and tests)
        juce::Rectangle<float> getKnobArea() const;
        float textHeight() const noexcept { return layout == Layout::stacked ? labelSize * 2.9f + 4.0f : labelSize * 2.0f + 4.0f; }

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        bool keyPressed (const juce::KeyPress&) override;
        void focusGained (FocusChangeType) override { repaint(); }
        void focusLost (FocusChangeType) override   { repaint(); }
        void enablementChanged() override           { repaint(); }
        juce::String getTooltip() override;

        // Programmatic helpers (also used by tests)
        void setNormalisedAsGesture (float normalised);
        void resetToDefault();
        void showTextEntry();

    private:
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

        const EffectUiContext& ctx;
        std::string paramId;
        juce::RangedAudioParameter& param;
        const params::ParameterDefinition& def;
        juce::ParameterAttachment attachment;
        juce::Colour accent;
        juce::String label;
        Layout layout = Layout::below;
        float labelSize = 12.5f;
        std::function<juce::String()> valueOverride;

        float plainValue = 0.0f;
        float dragStartNormalised = 0.0f;
        float lastDragY = 0.0f;
        float dragNormalised = 0.0f;
        bool dragging = false;
        std::unique_ptr<juce::TextEditor> editor;

        float normalised() const { return def.toNormalised (plainValue); }
        juce::Rectangle<float> getValueArea() const;
        void commitText();
        void showMenu();
        bool isBipolar() const noexcept { return def.minValue < 0.0f && def.maxValue > 0.0f; }

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RotaryKnob)
    };
}
