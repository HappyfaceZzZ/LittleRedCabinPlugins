#include "RotaryKnob.h"
#include "Icons.h"

namespace lrc::ui
{
    namespace
    {
        constexpr float startAngle = -2.356194f;   // -135 degrees (from 12 o'clock, clockwise)
        constexpr float endAngle   =  2.356194f;
        constexpr float dragPixels = 220.0f;       // pixels for the full range
        constexpr float fineFactor = 0.1f;

        class KnobValueInterface : public juce::AccessibilityRangedNumericValueInterface
        {
        public:
            explicit KnobValueInterface (RotaryKnob& k) : knob (k) {}
            bool isReadOnly() const override { return false; }
            double getCurrentValue() const override { return knob.getPlainValue(); }
            void setValue (double v) override { knob.setNormalisedAsGesture ((float) normalisedFor (v)); }
            AccessibleValueRange getRange() const override { return { { minV, maxV }, 0.0 }; }

            double minV = 0, maxV = 1;
            std::function<double (double)> normalisedFor;
        private:
            RotaryKnob& knob;
        };
    }

    RotaryKnob::RotaryKnob (const EffectUiContext& context, const std::string& parameterId, juce::Colour accentColour)
        : ctx (context),
          paramId (parameterId),
          param (context.param (parameterId)),
          def (context.def (parameterId)),
          attachment (param, [this] (float v) { plainValue = v; repaint(); }, context.undoManager),
          accent (accentColour),
          label (juce::String (def.name).toUpperCase())
    {
        setWantsKeyboardFocus (true);
        setRepaintsOnMouseActivity (true);
        setTitle (def.name);
        setDescription (def.description);
        setHelpText ("Drag vertically, Shift for fine control. Double-click to reset.");
        attachment.sendInitialUpdate();
    }

    RotaryKnob::~RotaryKnob() = default;

    juce::String RotaryKnob::getValueText() const
    {
        if (valueOverride) return valueOverride();
        return juce::String (def.format (plainValue));
    }

    juce::Rectangle<float> RotaryKnob::getKnobArea() const
    {
        auto r = getLocalBounds().toFloat();
        if (layout != Layout::none) r.removeFromBottom (textHeight());
        const float size = juce::jmin (r.getWidth(), r.getHeight());
        return r.withSizeKeepingCentre (size, size);
    }

    juce::Rectangle<float> RotaryKnob::getValueArea() const
    {
        if (layout == Layout::none) return {};
        return getLocalBounds().toFloat().removeFromBottom (textHeight());
    }

    void RotaryKnob::paint (juce::Graphics& g)
    {
        const bool enabled = isEnabled();
        const float alpha = enabled ? 1.0f : theme::disabledAlpha;
        const auto area = getKnobArea();
        const auto centre = area.getCentre();
        const float outer = area.getWidth() * 0.5f;

        // Geometry: ticks outermost, then the accent ring, then the disc.
        const float tickOuter = outer * 0.98f, tickInner = outer * 0.88f;
        const float ringRadius = outer * 0.76f, ringWidth = juce::jmax (2.5f, outer * 0.085f);
        const float discRadius = outer * 0.66f;

        // Calibration ticks (11, minimal)
        g.setColour (theme::textPrimary.withAlpha (0.75f * alpha));
        for (int i = 0; i <= 10; ++i)
        {
            const float a = startAngle + (endAngle - startAngle) * (float) i / 10.0f;
            const float sx = std::sin (a), cy = -std::cos (a);
            g.drawLine (centre.x + sx * tickInner, centre.y + cy * tickInner,
                        centre.x + sx * tickOuter, centre.y + cy * tickOuter, juce::jmax (1.0f, outer * 0.022f));
        }

        // Accent arc ending exactly at the pointer
        const float n = normalised();
        const float pointerAngle = startAngle + (endAngle - startAngle) * n;
        const float arcFrom = isBipolar() ? startAngle + (endAngle - startAngle) * def.toNormalised (0.0f) : startAngle;
        if (std::abs (pointerAngle - arcFrom) > 0.001f)
        {
            juce::Path arc;
            arc.addCentredArc (centre.x, centre.y, ringRadius, ringRadius, 0.0f,
                               juce::jmin (arcFrom, pointerAngle), juce::jmax (arcFrom, pointerAngle), true);
            g.setColour (accent.withAlpha (alpha));
            g.strokePath (arc, juce::PathStrokeType (ringWidth, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        }

        // Disc
        g.setColour (theme::espresso.withAlpha (enabled ? 1.0f : 0.55f));
        g.fillEllipse (juce::Rectangle<float> (discRadius * 2.0f, discRadius * 2.0f).withCentre (centre));
        if (hasKeyboardFocus (false))
        {
            g.setColour (accent.withAlpha (0.9f));
            g.drawEllipse (juce::Rectangle<float> (discRadius * 2.0f + 5.0f, discRadius * 2.0f + 5.0f).withCentre (centre), 1.2f);
        }

        // Pointer: thin ivory line from near the centre to near the rim
        const float px = std::sin (pointerAngle), py = -std::cos (pointerAngle);
        g.setColour (theme::textOnDark.withAlpha (enabled ? 1.0f : 0.6f));
        g.drawLine (centre.x + px * discRadius * 0.08f, centre.y + py * discRadius * 0.08f,
                    centre.x + px * discRadius * 0.86f, centre.y + py * discRadius * 0.86f,
                    juce::jmax (1.6f, outer * 0.04f));

        // Randomize lock
        if (ctx.locks != nullptr && ctx.locks->isLocked (paramId))
        {
            const float s = juce::jmax (10.0f, outer * 0.22f);
            icons::draw (g, icons::Icon::lockClosed,
                         juce::Rectangle<float> (s, s).withCentre ({ centre.x + outer * 0.82f, centre.y - outer * 0.82f }),
                         theme::textSecondary);
        }

        // Name and value
        if (layout == Layout::stacked)
        {
            const auto textArea = getValueArea().withTrimmedTop (2.0f);
            const float lineH = labelSize * 1.45f;
            g.setColour (theme::textPrimary.withAlpha (alpha));
            g.setFont (theme::caps (labelSize, 0.14f));
            g.drawText (label, textArea.withHeight (lineH).expanded (12.0f, 0.0f), juce::Justification::centred, false);
            g.setColour ((isMouseOver (true) && enabled ? theme::textPrimary : theme::textSecondary).withAlpha (alpha));
            g.setFont (theme::caps (labelSize, 0.10f, false));
            g.drawText (getValueText().toUpperCase(), textArea.withTrimmedTop (lineH).withHeight (lineH).expanded (12.0f, 0.0f),
                        juce::Justification::centred, false);
        }
        else if (layout == Layout::below)
        {
            const auto textArea = getValueArea();
            const juce::String valueText = getValueText().toUpperCase();
            // A long name and value shrink a little to fit the knob's width
            float size = labelSize;
            {
                const float w = theme::textWidth (theme::caps (size, 0.16f), label) + size * 1.1f
                              + theme::textWidth (theme::caps (size, 0.10f, false), valueText);
                if (w > textArea.getWidth() - 4.0f) size = juce::jmax (labelSize * 0.75f, size * (textArea.getWidth() - 4.0f) / w);
            }
            const auto nameFont = theme::caps (size, 0.16f);
            const auto valueFont = theme::caps (size, 0.10f, false);
            const float gap = size * 1.1f;
            const float wName = theme::textWidth (nameFont, label), wValue = theme::textWidth (valueFont, valueText);
            const float total = wName + gap + wValue;
            float x = textArea.getCentreX() - total * 0.5f;
            const auto row = textArea.withTrimmedTop (2.0f).withHeight (labelSize * 1.6f);

            g.setColour (theme::textPrimary.withAlpha (alpha));
            g.setFont (nameFont);
            g.drawText (label, juce::Rectangle<float> (x, row.getY(), wName + 2.0f, row.getHeight()), juce::Justification::centredLeft, false);
            x += wName + gap;
            g.setColour ((isMouseOver (true) && enabled ? theme::textPrimary : theme::textSecondary).withAlpha (alpha));
            g.setFont (valueFont);
            g.drawText (valueText, juce::Rectangle<float> (x, row.getY(), wValue + 2.0f, row.getHeight()), juce::Justification::centredLeft, false);
        }
    }

    void RotaryKnob::mouseDown (const juce::MouseEvent& e)
    {
        if (! isEnabled() || editor != nullptr) return;
        if (e.mods.isPopupMenu()) { showMenu(); return; }
        if (e.mods.isCommandDown() || e.mods.isCtrlDown()) { resetToDefault(); return; }

        // A single click on the value text starts typing; dragging works everywhere.
        dragging = false;
        dragStartNormalised = normalised();
        dragNormalised = dragStartNormalised;
        lastDragY = (float) e.position.y;
    }

    void RotaryKnob::mouseDrag (const juce::MouseEvent& e)
    {
        if (! isEnabled() || e.mods.isPopupMenu() || editor != nullptr) return;
        if (! dragging)
        {
            if (e.getDistanceFromDragStart() < 2) return;
            dragging = true;
            attachment.beginGesture();
            e.source.enableUnboundedMouseMovement (true);
        }
        // Incremental, so pressing or releasing Shift mid-drag never jumps.
        const float dy = lastDragY - (float) e.position.y;
        lastDragY = (float) e.position.y;
        const float speed = e.mods.isShiftDown() ? fineFactor : 1.0f;
        dragNormalised = juce::jlimit (0.0f, 1.0f, dragNormalised + dy / dragPixels * speed);
        attachment.setValueAsPartOfGesture (def.fromNormalised (dragNormalised));
    }

    void RotaryKnob::mouseUp (const juce::MouseEvent& e)
    {
        if (dragging)
        {
            dragging = false;
            attachment.endGesture();
            e.source.enableUnboundedMouseMovement (false);
            return;
        }
        if (isEnabled() && ! e.mods.isPopupMenu() && e.getNumberOfClicks() == 1
            && getValueArea().contains (e.position) && e.mouseWasClicked())
            showTextEntry();
    }

    void RotaryKnob::mouseDoubleClick (const juce::MouseEvent& e)
    {
        if (isEnabled() && getKnobArea().contains (e.position)) resetToDefault();
    }

    void RotaryKnob::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
    {
        if (! isEnabled()) return;
        const float delta = (std::abs (w.deltaY) > std::abs (w.deltaX) ? w.deltaY : -w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
        if (delta == 0.0f) return;
        float step = (e.mods.isShiftDown() ? 0.004f : 0.03f) * (delta > 0 ? 1.0f : -1.0f);
        if (def.isDiscrete() && def.maxValue > def.minValue)
        {
            // one choice per notch
            const float v = def.clamp (plainValue + (delta > 0 ? 1.0f : -1.0f) * (def.step > 0 ? def.step : 1.0f));
            attachment.setValueAsCompleteGesture (v);
            return;
        }
        attachment.setValueAsCompleteGesture (def.fromNormalised (normalised() + step));
    }

    bool RotaryKnob::keyPressed (const juce::KeyPress& k)
    {
        if (! isEnabled()) return false;
        const bool fine = k.getModifiers().isShiftDown();
        float step = def.isDiscrete() ? 1.0f / juce::jmax (1.0f, (def.maxValue - def.minValue) / juce::jmax (1.0f, def.step)) : (fine ? 0.002f : 0.01f);
        const int code = k.getKeyCode();
        auto nudge = [&] (float d) { attachment.setValueAsCompleteGesture (def.fromNormalised (normalised() + d)); return true; };

        if (code == juce::KeyPress::upKey || code == juce::KeyPress::rightKey)   return nudge (step);
        if (code == juce::KeyPress::downKey || code == juce::KeyPress::leftKey)  return nudge (-step);
        if (code == juce::KeyPress::pageUpKey)   return nudge (0.1f);
        if (code == juce::KeyPress::pageDownKey) return nudge (-0.1f);
        if (code == juce::KeyPress::homeKey) { attachment.setValueAsCompleteGesture (def.minValue); return true; }
        if (code == juce::KeyPress::endKey)  { attachment.setValueAsCompleteGesture (def.maxValue); return true; }
        if (code == juce::KeyPress::returnKey) { showTextEntry(); return true; }
        if (code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey) { resetToDefault(); return true; }
        return false;
    }

    juce::String RotaryKnob::getTooltip()
    {
        juce::String t (def.description);
        if (ctx.locks != nullptr && ctx.locks->isLocked (paramId)) t << "\n(Locked for randomize)";
        return t;
    }

    void RotaryKnob::setNormalisedAsGesture (float n)
    {
        attachment.setValueAsCompleteGesture (def.fromNormalised (n));
    }

    void RotaryKnob::resetToDefault()
    {
        attachment.setValueAsCompleteGesture (def.defaultValue);
    }

    void RotaryKnob::showTextEntry()
    {
        if (editor != nullptr) return;
        editor = std::make_unique<juce::TextEditor>();
        editor->setFont (theme::mono (labelSize + 1.0f));
        editor->setJustification (juce::Justification::centred);
        editor->setText (juce::String (def.format (plainValue, false)), false);
        editor->setSelectAllWhenFocused (true);
        editor->setIndents (4, 2);
        auto area = getValueArea();
        if (area.isEmpty()) area = getKnobArea().withSizeKeepingCentre (getKnobArea().getWidth(), labelSize * 2.0f);
        editor->setBounds (area.withSizeKeepingCentre (juce::jmin (area.getWidth(), 96.0f), labelSize * 1.9f).toNearestInt());
        editor->onReturnKey = [this] { commitText(); };
        editor->onEscapeKey = [this] { juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<RotaryKnob> (this)] { if (sp) sp->editor.reset(); }); };
        editor->onFocusLost = [this] { commitText(); };
        addAndMakeVisible (*editor);
        editor->grabKeyboardFocus();
    }

    void RotaryKnob::commitText()
    {
        if (editor == nullptr) return;
        float v = plainValue;
        if (def.parse (editor->getText().toStdString(), v))
            attachment.setValueAsCompleteGesture (v);
        // Remove the editor after its callbacks have returned
        juce::MessageManager::callAsync ([sp = juce::Component::SafePointer<RotaryKnob> (this)] { if (sp) sp->editor.reset(); });
    }

    void RotaryKnob::showMenu()
    {
        juce::PopupMenu m;
        m.addSectionHeader (def.name + std::string (": ") + def.format (plainValue));
        m.addItem (1, "Enter value...");
        m.addItem (2, "Reset to default (" + juce::String (def.format (def.defaultValue)) + ")");
        if (ctx.locks != nullptr)
            m.addItem (3, "Lock for randomize", true, ctx.locks->isLocked (paramId));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [sp = juce::Component::SafePointer<RotaryKnob> (this)] (int r)
                         {
                             if (sp == nullptr) return;
                             if (r == 1) sp->showTextEntry();
                             if (r == 2) sp->resetToDefault();
                             if (r == 3 && sp->ctx.locks != nullptr)
                             {
                                 sp->ctx.locks->setLocked (sp->paramId, ! sp->ctx.locks->isLocked (sp->paramId));
                                 sp->repaint();
                             }
                         });
    }

    std::unique_ptr<juce::AccessibilityHandler> RotaryKnob::createAccessibilityHandler()
    {
        auto value = std::make_unique<KnobValueInterface> (*this);
        value->minV = def.minValue;
        value->maxV = def.maxValue;
        const auto d = def;
        value->normalisedFor = [d] (double v) { return (double) d.toNormalised ((float) v); };
        return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::slider,
                                                             juce::AccessibilityActions{},
                                                             juce::AccessibilityHandler::Interfaces { std::move (value) });
    }
}
