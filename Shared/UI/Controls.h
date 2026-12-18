#pragma once

// Small parameter-bound controls shared by every effect UI.

#include "Theme.h"
#include "Icons.h"
#include "EffectUiContext.h"

namespace lrc::ui
{
    // Joined keys for a choice parameter (CLASSIC | ENSEMBLE | DIMENSION).
    // The selected key is espresso with ivory text.
    class SegmentedControl : public juce::Component
    {
    public:
        SegmentedControl (const EffectUiContext& ctx, const std::string& paramId);
        void setGap (float g) { gap = g; repaint(); }
        void setFontSize (float s) { fontSize = s; repaint(); }
        // Room kept free on the right of a selected key (for controls laid over it); its
        // label moves to the left and the key grows by most of the room
        void setLabelInset (int index, float rightInset);
        juce::Rectangle<float> getSegmentBounds (int i) const { return segment (i); }
        int getSelectedIndex() const noexcept { return selected; }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseMove (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        bool keyPressed (const juce::KeyPress&) override;
        void select (int index);
    private:
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
        juce::Rectangle<float> segment (int i) const;
        juce::ParameterAttachment attachment;
        juce::StringArray items;
        int selected = 0;
        float gap = 18.0f, fontSize = 12.5f;
        int insetIndex = -1;
        float insetWidth = 0.0f;
    };

    // Pill switch for a boolean parameter. `inverted` shows "on" when the parameter
    // is off (an "active" switch bound to a bypass parameter).
    class ToggleSwitch : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        ToggleSwitch (const EffectUiContext& ctx, const std::string& paramId, juce::Colour accent, bool inverted = false);
        bool isOn() const noexcept { return on; }
        void setOnDark (bool d) { onDark = d; repaint(); }
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        bool keyPressed (const juce::KeyPress&) override;
        void toggle();
    private:
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
        juce::ParameterAttachment attachment;
        juce::Colour accent;
        bool inverted, on = false, onDark = false;
    };

    // Thin horizontal slider (a line and a round thumb) for the dark footer.
    class HorizontalSlider : public juce::Component, public juce::TooltipClient
    {
    public:
        HorizontalSlider (const EffectUiContext& ctx, const std::string& paramId, juce::Colour accent);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
        bool keyPressed (const juce::KeyPress&) override;
        juce::String getTooltip() override { return juce::String (def.description); }
        juce::String getValueText() const { return juce::String (def.format (value)); }
    private:
        juce::Rectangle<float> track() const;
        float valueFromX (float x, bool fine) const;
        const params::ParameterDefinition& def;
        juce::ParameterAttachment attachment;
        juce::Colour accent;
        float value = 0.0f, dragN = 0.0f, lastX = 0.0f;
        bool dragging = false;
    };

    // Icon-only button (undo, gear, lock, chevrons...).
    class IconButton : public juce::Button
    {
    public:
        IconButton (const juce::String& name, icons::Icon i) : juce::Button (name), icon (i) { setTooltip (name); }
        void setIcon (icons::Icon i) { icon = i; repaint(); }
        // Fixed colours; without them the icon follows the current palette's text colours
        void setColours (juce::Colour normal, juce::Colour over) { colour = normal; overColour = over; customColours = true; repaint(); }
        void setIconScale (float s) { scale = s; repaint(); }
        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            auto r = getLocalBounds().toFloat();
            const float s = juce::jmin (r.getWidth(), r.getHeight()) * scale;
            const auto normal = customColours ? colour : theme::textPrimary;
            const auto hover = customColours ? overColour : theme::textSecondary;
            auto c = isEnabled() ? (over || down ? hover : normal) : normal.withAlpha (theme::disabledAlpha);
            if (getToggleState()) c = hover;
            icons::draw (g, icon, r.withSizeKeepingCentre (s, s).translated (0.0f, down ? 0.5f : 0.0f), c);
        }
    private:
        icons::Icon icon;
        juce::Colour colour, overColour;
        bool customColours = false;
        float scale = 0.62f;
    };

    // Text key in the house style (ivory outline / espresso when toggled). An optional
    // fill colour makes a highlighted action key (the mustard RANDOMIZE key).
    class KeyButton : public juce::Button
    {
    public:
        explicit KeyButton (const juce::String& text) : juce::Button (text) { setButtonText (text); }
        void setFill (juce::Colour c) { fill = c; hasFill = true; repaint(); }
        void setIcon (icons::Icon i) { icon = i; hasIcon = true; repaint(); }
        void setFontSize (float s) { fontSize = s; repaint(); }
        // Small dropdown chevron after the text (menus)
        void setDropdownArrow (bool b) { dropdown = b; repaint(); }
        // On a dark surface: faint ivory outline when off, accent fill when on.
        void setOnDark (bool d, juce::Colour onColour) { onDark = d; darkOn = onColour; repaint(); }
        void paintButton (juce::Graphics& g, bool over, bool down) override;
    private:
        juce::Colour fill, darkOn;
        bool hasFill = false, hasIcon = false, onDark = false, dropdown = false;
        icons::Icon icon = icons::Icon::dice;
        float fontSize = 11.5f;
    };
}
