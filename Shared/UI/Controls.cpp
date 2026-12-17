#include "Controls.h"

namespace lrc::ui
{
    // ---------------------------------------------------------------------------------
    // SegmentedControl
    // ---------------------------------------------------------------------------------
    SegmentedControl::SegmentedControl (const EffectUiContext& ctx, const std::string& paramId)
        : attachment (ctx.param (paramId), [this] (float v) { selected = (int) std::lround (v); repaint(); }, ctx.undoManager)
    {
        for (auto& c : ctx.def (paramId).choices) items.add (juce::String (c).toUpperCase());
        setWantsKeyboardFocus (true);
        setTitle (ctx.def (paramId).name);
        attachment.sendInitialUpdate();
    }

    juce::Rectangle<float> SegmentedControl::segment (int i) const
    {
        const int n = juce::jmax (1, items.size());
        // A selected key with an inset grows by most of the inset, taken from the others
        const int grown = insetIndex == selected && insetWidth > 0.0f ? selected : -1;
        const float extra = grown >= 0 ? insetWidth * 0.75f : 0.0f;
        const float w = ((float) getWidth() - gap * (float) (n - 1) - extra) / (float) n;
        float x = 0.0f;
        for (int k = 0; k < i; ++k) x += w + (k == grown ? extra : 0.0f) + gap;
        return { x, 0.0f, w + (i == grown ? extra : 0.0f), (float) getHeight() };
    }

    void SegmentedControl::paint (juce::Graphics& g)
    {
        const auto mouse = getMouseXYRelative().toFloat();
        for (int i = 0; i < items.size(); ++i)
        {
            const auto r = segment (i);
            const bool on = i == selected;
            const bool over = isMouseOver() && r.contains (mouse);
            theme::drawKey (g, r, on, over && isEnabled(), false);
            g.setColour (on ? theme::textOnDark : theme::textPrimary);
            g.setFont (theme::caps (fontSize, 0.2f));
            if (on && i == insetIndex && insetWidth > 0.0f)
                g.drawText (items[i], r.withTrimmedRight (insetWidth).withTrimmedLeft (12.0f), juce::Justification::centredLeft, false);
            else
                g.drawText (items[i], r, juce::Justification::centred, false);
        }
        if (hasKeyboardFocus (false))
        {
            g.setColour (theme::sage);
            g.drawRoundedRectangle (segment (selected).expanded (2.5f), theme::radius + 2.0f, 1.2f);
        }
    }

    void SegmentedControl::setLabelInset (int index, float rightInset)
    {
        if (index == insetIndex && juce::approximatelyEqual (rightInset, insetWidth)) return;
        insetIndex = index;
        insetWidth = rightInset;
        repaint();
    }

    void SegmentedControl::select (int index)
    {
        index = juce::jlimit (0, items.size() - 1, index);
        if (index != selected) attachment.setValueAsCompleteGesture ((float) index);
    }

    void SegmentedControl::mouseUp (const juce::MouseEvent& e)
    {
        if (! isEnabled() || ! e.mouseWasClicked()) return;
        for (int i = 0; i < items.size(); ++i)
            if (segment (i).contains (e.position)) select (i);
    }

    bool SegmentedControl::keyPressed (const juce::KeyPress& k)
    {
        if (k.getKeyCode() == juce::KeyPress::leftKey)  { select (selected - 1); return true; }
        if (k.getKeyCode() == juce::KeyPress::rightKey) { select (selected + 1); return true; }
        return false;
    }

    std::unique_ptr<juce::AccessibilityHandler> SegmentedControl::createAccessibilityHandler()
    {
        struct Value : juce::AccessibilityTextValueInterface
        {
            explicit Value (SegmentedControl& s) : owner (s) {}
            bool isReadOnly() const override { return false; }
            juce::String getCurrentValueAsString() const override { return owner.items[owner.selected]; }
            void setValueAsString (const juce::String& v) override { owner.select (owner.items.indexOf (v.toUpperCase())); }
            SegmentedControl& owner;
        };
        return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::comboBox, juce::AccessibilityActions{},
                                                             juce::AccessibilityHandler::Interfaces { std::make_unique<Value> (*this) });
    }

    // ---------------------------------------------------------------------------------
    // ToggleSwitch
    // ---------------------------------------------------------------------------------
    ToggleSwitch::ToggleSwitch (const EffectUiContext& ctx, const std::string& paramId, juce::Colour a, bool inv)
        : attachment (ctx.param (paramId), [this] (float v) { on = (v >= 0.5f) != inverted; repaint(); }, ctx.undoManager),
          accent (a), inverted (inv)
    {
        setWantsKeyboardFocus (true);
        setTitle (ctx.def (paramId).name);
        setTooltip (ctx.def (paramId).description);
        attachment.sendInitialUpdate();
    }

    void ToggleSwitch::toggle()
    {
        const bool newOn = ! on;
        attachment.setValueAsCompleteGesture ((newOn != inverted) ? 1.0f : 0.0f);
    }

    void ToggleSwitch::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat();
        const float h = juce::jmin (r.getHeight(), r.getWidth() * 0.55f);
        auto pill = r.withSizeKeepingCentre (h * 1.85f, h).reduced (0.5f);
        const float alpha = isEnabled() ? 1.0f : theme::disabledAlpha;
        const auto trackColour = onDark ? (on ? accent : theme::meterTrack) : (on ? theme::espresso : theme::surfaceSunken);
        g.setColour (trackColour.withAlpha (alpha));
        g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);
        if (! on && ! onDark)
        {
            g.setColour (theme::textPrimary.withAlpha (0.45f * alpha));
            g.drawRoundedRectangle (pill, pill.getHeight() * 0.5f, 1.0f);
        }
        const float d = pill.getHeight() - 5.0f;
        const float x = on ? pill.getRight() - d - 2.5f : pill.getX() + 2.5f;
        const auto knobColour = on ? (onDark ? theme::espresso : accent) : (onDark ? theme::textOnDarkDim : theme::textSecondary);
        g.setColour (knobColour.withAlpha (alpha));
        g.fillEllipse (x, pill.getY() + 2.5f, d, d);
        if (hasKeyboardFocus (false))
        {
            g.setColour (theme::sage);
            g.drawRoundedRectangle (pill.expanded (2.5f), pill.getHeight() * 0.5f + 2.5f, 1.2f);
        }
    }

    void ToggleSwitch::mouseUp (const juce::MouseEvent& e)
    {
        if (isEnabled() && e.mouseWasClicked() && getLocalBounds().contains (e.getPosition())) toggle();
    }

    bool ToggleSwitch::keyPressed (const juce::KeyPress& k)
    {
        if (k == juce::KeyPress::spaceKey || k == juce::KeyPress::returnKey) { toggle(); return true; }
        return false;
    }

    std::unique_ptr<juce::AccessibilityHandler> ToggleSwitch::createAccessibilityHandler()
    {
        return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::toggleButton,
            juce::AccessibilityActions().addAction (juce::AccessibilityActionType::toggle, [this] { toggle(); })
                                        .addAction (juce::AccessibilityActionType::press, [this] { toggle(); }));
    }

    // ---------------------------------------------------------------------------------
    // HorizontalSlider
    // ---------------------------------------------------------------------------------
    HorizontalSlider::HorizontalSlider (const EffectUiContext& ctx, const std::string& paramId, juce::Colour a)
        : def (ctx.def (paramId)),
          attachment (ctx.param (paramId), [this] (float v) { value = v; repaint(); }, ctx.undoManager),
          accent (a)
    {
        setWantsKeyboardFocus (true);
        setTitle (def.name);
        attachment.sendInitialUpdate();
    }

    juce::Rectangle<float> HorizontalSlider::track() const
    {
        return getLocalBounds().toFloat().reduced (8.0f, 0.0f);
    }

    void HorizontalSlider::paint (juce::Graphics& g)
    {
        const auto t = track();
        const float y = t.getCentreY();
        const float n = def.toNormalised (value);
        const float x = t.getX() + n * t.getWidth();
        g.setColour (theme::meterTrack);
        g.fillRoundedRectangle (t.getX(), y - 1.5f, t.getWidth(), 3.0f, 1.5f);
        const bool bipolar = def.minValue < 0 && def.maxValue > 0;
        const float from = bipolar ? t.getX() + def.toNormalised (0.0f) * t.getWidth() : t.getX();
        g.setColour (theme::textOnDark);
        g.fillRoundedRectangle (juce::jmin (from, x), y - 1.5f, std::abs (x - from), 3.0f, 1.5f);
        if (bipolar)
        {
            g.setColour (theme::textOnDarkFaint);
            g.fillRect (from - 0.5f, y - 5.0f, 1.0f, 10.0f);
        }
        const float d = juce::jmin (16.0f, (float) getHeight() - 4.0f);
        g.setColour (theme::textOnDark);
        g.fillEllipse (x - d * 0.5f, y - d * 0.5f, d, d);
        g.setColour (hasKeyboardFocus (false) ? accent : theme::espresso);
        g.drawEllipse (x - d * 0.5f + 1.0f, y - d * 0.5f + 1.0f, d - 2.0f, d - 2.0f, 1.5f);
    }

    float HorizontalSlider::valueFromX (float x, bool) const
    {
        const auto t = track();
        return def.fromNormalised ((x - t.getX()) / t.getWidth());
    }

    void HorizontalSlider::mouseDown (const juce::MouseEvent& e)
    {
        if (! isEnabled() || e.mods.isPopupMenu()) return;
        if (e.mods.isCommandDown() || e.mods.isCtrlDown()) { attachment.setValueAsCompleteGesture (def.defaultValue); return; }
        dragging = true;
        attachment.beginGesture();
        dragN = def.toNormalised (value);
        lastX = (float) e.position.x;
        // jump to the click unless the thumb itself was grabbed
        const auto t = track();
        const float thumbX = t.getX() + dragN * t.getWidth();
        if (std::abs (e.position.x - thumbX) > 10.0f)
        {
            dragN = juce::jlimit (0.0f, 1.0f, (e.position.x - t.getX()) / t.getWidth());
            attachment.setValueAsPartOfGesture (def.fromNormalised (dragN));
        }
    }

    void HorizontalSlider::mouseDrag (const juce::MouseEvent& e)
    {
        if (! dragging) return;
        const float dx = (float) e.position.x - lastX;
        lastX = (float) e.position.x;
        dragN = juce::jlimit (0.0f, 1.0f, dragN + dx / track().getWidth() * (e.mods.isShiftDown() ? 0.1f : 1.0f));
        attachment.setValueAsPartOfGesture (def.fromNormalised (dragN));
    }

    void HorizontalSlider::mouseUp (const juce::MouseEvent&)
    {
        if (dragging) { dragging = false; attachment.endGesture(); }
    }

    void HorizontalSlider::mouseDoubleClick (const juce::MouseEvent&)
    {
        attachment.setValueAsCompleteGesture (def.defaultValue);
    }

    void HorizontalSlider::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
    {
        const float d = (std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : -w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
        if (d == 0.0f) return;
        attachment.setValueAsCompleteGesture (def.fromNormalised (def.toNormalised (value) + (d > 0 ? 1.0f : -1.0f) * (e.mods.isShiftDown() ? 0.005f : 0.025f)));
    }

    bool HorizontalSlider::keyPressed (const juce::KeyPress& k)
    {
        const float step = k.getModifiers().isShiftDown() ? 0.005f : 0.025f;
        if (k.getKeyCode() == juce::KeyPress::rightKey || k.getKeyCode() == juce::KeyPress::upKey)
        { attachment.setValueAsCompleteGesture (def.fromNormalised (def.toNormalised (value) + step)); return true; }
        if (k.getKeyCode() == juce::KeyPress::leftKey || k.getKeyCode() == juce::KeyPress::downKey)
        { attachment.setValueAsCompleteGesture (def.fromNormalised (def.toNormalised (value) - step)); return true; }
        return false;
    }

    // ---------------------------------------------------------------------------------
    // KeyButton
    // ---------------------------------------------------------------------------------
    void KeyButton::paintButton (juce::Graphics& g, bool over, bool down)
    {
        auto r = getLocalBounds().toFloat();
        if (onDark)
        {
            const auto shape = theme::keyShape (r.reduced (0.5f), isConnectedOnLeft(), isConnectedOnRight());
            if (getToggleState()) { g.setColour (over ? darkOn.brighter (0.08f) : darkOn); g.fillPath (shape); }
            else if (over || down) { g.setColour (theme::display.brighter (0.15f)); g.fillPath (shape); }
            g.setColour (getToggleState() ? darkOn : theme::textOnDarkFaint);
            g.strokePath (shape, juce::PathStrokeType (1.0f));
        }
        else if (hasFill)
        {
            auto c = fill;
            if (over) c = c.brighter (0.06f);
            if (down) c = c.darker (0.08f);
            g.setColour (isEnabled() ? c : c.withAlpha (theme::disabledAlpha));
            g.fillPath (theme::keyShape (r.reduced (0.5f), isConnectedOnLeft(), isConnectedOnRight()));
        }
        else
        {
            theme::drawKey (g, r, getToggleState(), over && isEnabled(), down, isConnectedOnLeft(), isConnectedOnRight());
        }

        auto textColour = onDark ? (getToggleState() ? theme::espresso : theme::textOnDark)
                                 : (getToggleState() && ! hasFill ? theme::textOnDark : theme::textPrimary);
        if (! isEnabled()) textColour = textColour.withAlpha (theme::disabledAlpha);
        const auto font = theme::caps (fontSize, 0.14f);
        const juce::String caption = getButtonText().toUpperCase();
        float textW = theme::textWidth (font, caption);
        float iconS = hasIcon ? fontSize * 1.6f : 0.0f;
        const float gap = hasIcon ? fontSize * 0.7f : 0.0f;
        const float arrowS = dropdown ? fontSize * 1.1f : 0.0f;
        const float arrowGap = dropdown ? fontSize * 0.8f : 0.0f;
        float x = r.getCentreX() - (textW + iconS + gap + arrowGap + arrowS) * 0.5f;
        if (hasIcon)
        {
            icons::draw (g, icon, juce::Rectangle<float> (x, r.getCentreY() - iconS * 0.5f, iconS, iconS), textColour);
            x += iconS + gap;
        }
        g.setColour (textColour);
        g.setFont (font);
        g.drawText (caption, juce::Rectangle<float> (x, r.getY(), textW + 4.0f, r.getHeight()), juce::Justification::centredLeft, false);
        if (dropdown)
            icons::draw (g, icons::Icon::chevronDown,
                         juce::Rectangle<float> (x + textW + arrowGap, r.getCentreY() - arrowS * 0.5f, arrowS, arrowS), textColour);
    }
}
