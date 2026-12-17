#include "FocusBandStrip.h"

namespace lrc::ui
{
    namespace cp = params::common;

    FocusBandStrip::FocusBandStrip (const EffectUiContext& c, juce::Colour a)
        : ctx (c), accent (a),
          enabled (c, cp::ids::bandOn, a),
          lowAttachment (c.param (cp::ids::bandLow), [this] (float) { repaint(); }, c.undoManager),
          highAttachment (c.param (cp::ids::bandHigh), [this] (float) { repaint(); }, c.undoManager),
          soloAttachment (c.param (cp::ids::bandSolo), [this] (float v) { soloOn = v >= 0.5f; repaint(); }, c.undoManager)
    {
        addAndMakeVisible (enabled);
        enabled.setTooltip ("Process only the focus band; everything outside it passes untouched");
        lowAttachment.sendInitialUpdate();
        highAttachment.sendInitialUpdate();
        soloAttachment.sendInitialUpdate();
        setTitle ("Focus band");
        setRepaintsOnMouseActivity (true);
    }

    float FocusBandStrip::low() const  { return ctx.value (cp::ids::bandLow); }
    float FocusBandStrip::high() const { return ctx.value (cp::ids::bandHigh); }

    float FocusBandStrip::xForHz (float hz) const noexcept
    {
        const float t = std::log (juce::jlimit (cp::bandMinHz, cp::bandMaxHz, hz) / cp::bandMinHz)
                        / std::log (cp::bandMaxHz / cp::bandMinHz);
        return track.getX() + t * track.getWidth();
    }

    float FocusBandStrip::hzForX (float x) const noexcept
    {
        const float t = juce::jlimit (0.0f, 1.0f, (x - track.getX()) / juce::jmax (1.0f, track.getWidth()));
        return cp::bandMinHz * std::pow (cp::bandMaxHz / cp::bandMinHz, t);
    }

    void FocusBandStrip::resized()
    {
        auto r = getLocalBounds().toFloat();
        labelArea = r.removeFromLeft (52.0f);
        enabled.setBounds (r.removeFromLeft (44.0f).withSizeKeepingCentre (40.0f, 20.0f).toNearestInt());
        r.removeFromLeft (14.0f);
        soloArea = r.removeFromRight (58.0f).withSizeKeepingCentre (58.0f, 26.0f);
        r.removeFromRight (14.0f);
        track = r.withSizeKeepingCentre (r.getWidth(), juce::jmin (30.0f, r.getHeight()));
    }

    void FocusBandStrip::paint (juce::Graphics& g)
    {
        const bool on = ctx.value (cp::ids::bandOn) >= 0.5f;

        g.setColour (theme::textPrimary);
        g.setFont (theme::caps (11.5f, 0.2f));
        g.drawText ("BAND", labelArea, juce::Justification::centredLeft, false);

        // Track with a log frequency grid
        g.setColour (theme::surfaceSunken);
        g.fillRoundedRectangle (track, theme::radius);
        g.setFont (theme::mono (9.0f));
        for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const float x = xForHz (hz);
            g.setColour (theme::hairline);
            g.fillRect (x, track.getY() + 4.0f, 1.0f, track.getHeight() - 8.0f);
            g.setColour (theme::textSecondary.withAlpha (0.8f));
            const juce::String s = hz >= 1000.0f ? juce::String ((int) (hz / 1000.0f)) + "k" : juce::String ((int) hz);
            g.drawText (s, juce::Rectangle<float> (x + 3.0f, track.getY(), 30.0f, track.getHeight()), juce::Justification::centredLeft, false);
        }

        // The band
        const float x0 = xForHz (low()), x1 = xForHz (juce::jmax (high(), low() * cp::bandMinRatio));
        const auto band = juce::Rectangle<float> (x0, track.getY(), juce::jmax (2.0f, x1 - x0), track.getHeight());
        g.setColour (on ? accent : theme::surfaceSunken.interpolatedWith (theme::divider, 0.55f));   // opaque: hides the grid
        g.fillRoundedRectangle (band, theme::radius);
        g.setColour (on ? theme::espresso : theme::textSecondary);
        for (auto [x, which] : { std::pair { x0, Drag::low }, std::pair { x1, Drag::high } })
        {
            const float w = (hover == which || drag == which) ? 3.0f : 2.0f;
            g.fillRect (x - w * 0.5f, track.getY(), w, track.getHeight());
        }
        auto fmtHz = [] (float hz) { return hz >= 1000.0f ? juce::String (hz / 1000.0f, hz >= 10000.0f ? 0 : 1) + " kHz"
                                                          : juce::String (juce::roundToInt (hz)) + " Hz"; };
        const juce::String text = fmtHz (low()) + " - " + fmtHz (high());
        const auto font = theme::mono (11.0f);
        const float textW = theme::textWidth (font, text) + 12.0f;
        g.setFont (font);
        if (band.getWidth() > textW)
        {
            g.setColour (on ? theme::espresso : theme::textPrimary);
            g.drawText (text, band, juce::Justification::centred, false);
        }
        else
        {
            // Narrow band: put the range text beside it, on the side with room
            const bool right = x1 + textW < track.getRight();
            const auto box = right ? juce::Rectangle<float> (x1 + 6.0f, track.getY(), textW, track.getHeight())
                                   : juce::Rectangle<float> (x0 - 6.0f - textW, track.getY(), textW, track.getHeight());
            g.setColour (theme::textPrimary);
            g.drawText (text, box, right ? juce::Justification::centredLeft : juce::Justification::centredRight, false);
        }

        // SOLO key
        theme::drawKey (g, soloArea, soloOn, soloArea.contains (getMouseXYRelative().toFloat()) && isMouseOver(), soloDown, false, false);
        g.setColour ((soloOn ? theme::textOnDark : theme::textPrimary).withAlpha (on ? 1.0f : theme::disabledAlpha + 0.2f));
        g.setFont (theme::caps (10.5f, 0.16f));
        g.drawText ("SOLO", soloArea, juce::Justification::centred, false);
    }

    FocusBandStrip::Drag FocusBandStrip::hitTest (float x) const noexcept
    {
        const float x0 = xForHz (low()), x1 = xForHz (high());
        const float grab = 7.0f;
        const float d0 = std::abs (x - x0), d1 = std::abs (x - x1);
        if (d0 <= grab || d1 <= grab) return d0 <= d1 ? Drag::low : Drag::high;
        if (x > x0 && x < x1) return Drag::both;
        return x < x0 ? Drag::low : Drag::high;
    }

    void FocusBandStrip::mouseMove (const juce::MouseEvent& e)
    {
        const auto h = track.contains (e.position) ? hitTest (e.position.x) : Drag::none;
        if (h != hover) { hover = h; repaint(); }
        setMouseCursor (h == Drag::low || h == Drag::high ? juce::MouseCursor::LeftRightResizeCursor
                        : h == Drag::both ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    }

    void FocusBandStrip::setEdge (juce::ParameterAttachment& a, const char* id, float hz)
    {
        const auto& d = ctx.def (id);
        a.setValueAsPartOfGesture (d.clamp (hz));
    }

    void FocusBandStrip::mouseDown (const juce::MouseEvent& e)
    {
        if (soloArea.contains (e.position)) { soloDown = true; repaint(); return; }
        if (! track.contains (e.position)) return;
        drag = hitTest (e.position.x);
        dragStartLow = low();
        dragStartHigh = high();
        dragStartX = e.position.x;
        lowAttachment.beginGesture();
        highAttachment.beginGesture();
        if (drag == Drag::low && std::abs (e.position.x - xForHz (low())) > 7.0f)  setEdge (lowAttachment, cp::ids::bandLow, hzForX (e.position.x));
        if (drag == Drag::high && std::abs (e.position.x - xForHz (high())) > 7.0f) setEdge (highAttachment, cp::ids::bandHigh, hzForX (e.position.x));
    }

    void FocusBandStrip::mouseDrag (const juce::MouseEvent& e)
    {
        if (drag == Drag::none) return;
        const float fine = e.mods.isShiftDown() ? 0.15f : 1.0f;
        const float x = dragStartX + (e.position.x - dragStartX) * fine;
        if (drag == Drag::low)
            setEdge (lowAttachment, cp::ids::bandLow, juce::jmin (hzForX (x), high() / cp::bandMinRatio));
        else if (drag == Drag::high)
            setEdge (highAttachment, cp::ids::bandHigh, juce::jmax (hzForX (x), low() * cp::bandMinRatio));
        else
        {
            // Move both edges by the same ratio, kept inside 20 Hz - 20 kHz
            float ratio = hzForX (xForHz (dragStartLow) + (x - dragStartX)) / dragStartLow;
            ratio = juce::jlimit (cp::bandMinHz / dragStartLow, cp::bandMaxHz / dragStartHigh, ratio);
            setEdge (lowAttachment, cp::ids::bandLow, dragStartLow * ratio);
            setEdge (highAttachment, cp::ids::bandHigh, dragStartHigh * ratio);
        }
    }

    void FocusBandStrip::mouseUp (const juce::MouseEvent& e)
    {
        if (soloDown)
        {
            soloDown = false;
            if (soloArea.contains (e.position))
            {
                soloAttachment.beginGesture();
                soloAttachment.setValueAsPartOfGesture (soloOn ? 0.0f : 1.0f);
                soloAttachment.endGesture();
            }
            repaint();
            return;
        }
        if (drag != Drag::none)
        {
            lowAttachment.endGesture();
            highAttachment.endGesture();
            drag = Drag::none;
            repaint();
        }
    }

    void FocusBandStrip::mouseDoubleClick (const juce::MouseEvent& e)
    {
        if (! track.contains (e.position)) return;
        const auto h = hitTest (e.position.x);
        const bool nearEdge = std::abs (e.position.x - xForHz (h == Drag::low ? low() : high())) <= 7.0f;
        lowAttachment.beginGesture();
        highAttachment.beginGesture();
        if (h == Drag::both || (h == Drag::low && nearEdge)) setEdge (lowAttachment, cp::ids::bandLow, ctx.def (cp::ids::bandLow).defaultValue);
        if (h == Drag::both || (h == Drag::high && nearEdge)) setEdge (highAttachment, cp::ids::bandHigh, ctx.def (cp::ids::bandHigh).defaultValue);
        lowAttachment.endGesture();
        highAttachment.endGesture();
    }

    void FocusBandStrip::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
    {
        if (! track.contains (e.position)) return;
        const float steps = (w.deltaY != 0.0f ? w.deltaY : w.deltaX) * (e.mods.isShiftDown() ? 0.02f : 0.12f);
        float ratio = std::pow (2.0f, steps);   // octaves
        ratio = juce::jlimit (cp::bandMinHz / low(), cp::bandMaxHz / high(), ratio);
        setBand (low() * ratio, high() * ratio);
    }

    void FocusBandStrip::setBand (float lowHz, float highHz)
    {
        lowAttachment.beginGesture();
        highAttachment.beginGesture();
        setEdge (lowAttachment, cp::ids::bandLow, lowHz);
        setEdge (highAttachment, cp::ids::bandHigh, highHz);
        lowAttachment.endGesture();
        highAttachment.endGesture();
    }

    juce::String FocusBandStrip::getTooltip()
    {
        const auto p = getMouseXYRelative().toFloat();
        if (soloArea.contains (p)) return "Solo: hear only the processed band";
        if (track.contains (p)) return "Drag the edges or the band; double-click to reset; wheel moves the band";
        return {};
    }
}
