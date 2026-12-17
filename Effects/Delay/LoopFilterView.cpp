#include "LoopFilterView.h"

namespace lrc::delay
{
    using namespace lrc::ui;

    LoopFilterView::LoopFilterView (const EffectUiContext& c, const VisualState& s)
        : ctx (c), state (s),
          lowAttachment (c.param (ids::lowCut), [this] (float) { repaint(); }, c.undoManager),
          highAttachment (c.param (ids::highCut), [this] (float) { repaint(); }, c.undoManager),
          toneAttachment (c.param (ids::tone), [this] (float) { repaint(); }, c.undoManager),
          algorithmAttachment (c.param (ids::algorithm), [this] (float) { repaint(); }, c.undoManager)
    {
        setOpaque (false);
        setTitle ("Loop filter");
        setDescription ("Drag Low Cut and High Cut left or right, drag Tone up or down");
    }

    void LoopFilterView::resized()
    {
        const auto area = getLocalBounds().toFloat();
        const bool small = area.getHeight() < 120.0f;
        plot = small ? area.reduced (26.0f, 6.0f).withTrimmedTop (30.0f).withTrimmedLeft (24.0f)
                     : area.reduced (26.0f, 20.0f).withTrimmedTop (22.0f).withTrimmedLeft (24.0f).withTrimmedBottom (14.0f);
    }

    float LoopFilterView::xForHz (float hz) const noexcept
    {
        const float t = std::log (juce::jlimit (minHz, maxHz, hz) / minHz) / std::log (maxHz / minHz);
        return plot.getX() + t * plot.getWidth();
    }
    float LoopFilterView::hzForX (float x) const noexcept
    {
        const float t = juce::jlimit (0.0f, 1.0f, (x - plot.getX()) / juce::jmax (1.0f, plot.getWidth()));
        return minHz * std::pow (maxHz / minHz, t);
    }
    float LoopFilterView::yForDb (float db) const noexcept
    {
        const float t = (topDb - juce::jlimit (bottomDb, topDb, db)) / (topDb - bottomDb);
        return plot.getY() + t * plot.getHeight();
    }

    float LoopFilterView::responseDb (float hz) const
    {
        return loopFilterResponseDb ((Algorithm) juce::roundToInt (ctx.value (ids::algorithm)),
                                     ctx.value (ids::lowCut), ctx.value (ids::highCut), ctx.value (ids::tone) * 0.01f,
                                     hz, state.sampleRate.load (std::memory_order_relaxed));
    }

    // The tone point sits between the cuts (geometric middle), where the tilt is easy to see
    float LoopFilterView::toneHandleHz() const
    {
        return std::sqrt (ctx.value (ids::lowCut) * ctx.value (ids::highCut));
    }

    juce::Point<float> LoopFilterView::handlePosition (Handle h) const
    {
        float hz = 1000.0f;
        if (h == Handle::lowCut)  hz = ctx.value (ids::lowCut);
        if (h == Handle::highCut) hz = ctx.value (ids::highCut);
        if (h == Handle::tone)    hz = toneHandleHz();
        return { xForHz (hz), yForDb (responseDb (hz)) };
    }

    LoopFilterView::Handle LoopFilterView::hitTest (juce::Point<float> p) const
    {
        Handle best = Handle::none;
        float bestDistance = 14.0f;
        for (auto h : { Handle::tone, Handle::lowCut, Handle::highCut })
        {
            const float d = handlePosition (h).getDistanceFrom (p);
            if (d < bestDistance) { bestDistance = d; best = h; }
        }
        return best;
    }

    const char* LoopFilterView::idFor (Handle h) const
    {
        return h == Handle::lowCut ? ids::lowCut : h == Handle::highCut ? ids::highCut : ids::tone;
    }
    juce::ParameterAttachment& LoopFilterView::attachmentFor (Handle h)
    {
        return h == Handle::lowCut ? lowAttachment : h == Handle::highCut ? highAttachment : toneAttachment;
    }

    void LoopFilterView::paint (juce::Graphics& g)
    {
        const auto area = getLocalBounds().toFloat();
        const bool small = area.getHeight() < 120.0f;
        const auto accent = theme::mustard;
        g.setColour (theme::display);
        g.fillRoundedRectangle (area, 2.0f);

        // Legend (the left side is the display's tab row)
        {
            auto hz = [] (float v)
            {
                if (v < 1000.0f) return juce::String (juce::roundToInt (v)) + " HZ";
                return juce::String (v * 0.001f, v < 9950.0f ? 1 : 0) + " KHZ";
            };
            const float lc = ctx.value (ids::lowCut), hc = ctx.value (ids::highCut), tn = ctx.value (ids::tone);
            juce::String right = "LOW " + (lc <= 20.5f ? juce::String ("OFF") : hz (lc))
                               + "   HIGH " + (hc >= 19950.0f ? juce::String ("OFF") : hz (hc))
                               + "   TONE " + juce::String (ctx.def (ids::tone).format (tn)).toUpperCase();
            g.setFont (theme::caps (12.0f, 0.2f));
            g.setColour (theme::textOnDark);
            g.drawText (right, juce::Rectangle<float> (area.getRight() - 16.0f - 420.0f, area.getY() + 14.0f, 420.0f, 16.0f),
                        juce::Justification::centredRight, false);
        }

        // Grid: decades and the 0 dB line
        g.setFont (theme::mono (10.0f));
        for (float f : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const float x = xForHz (f);
            g.setColour (theme::displayGrid);
            g.fillRect (x, plot.getY(), 1.0f, plot.getHeight());
            if (! small && (f == 100.0f || f == 1000.0f || f == 10000.0f))
            {
                g.setColour (theme::textOnDarkFaint);
                g.drawText (f >= 1000.0f ? juce::String ((int) (f / 1000.0f)) + "k" : juce::String ((int) f),
                            juce::Rectangle<float> (x - 20.0f, plot.getBottom() + 2.0f, 40.0f, 12.0f), juce::Justification::centred, false);
            }
        }
        g.setColour (theme::displayLine);
        g.fillRect (plot.getX(), yForDb (0.0f), plot.getWidth(), 1.0f);
        if (! small)
        {
            g.setColour (theme::textOnDarkFaint);
            g.drawText ("0 dB", juce::Rectangle<float> (plot.getX() - 44.0f, yForDb (0.0f) - 6.0f, 40.0f, 12.0f), juce::Justification::centredRight, false);
            g.drawText ("-24", juce::Rectangle<float> (plot.getX() - 44.0f, yForDb (-24.0f) - 6.0f, 40.0f, 12.0f), juce::Justification::centredRight, false);
            g.setColour (theme::displayGrid);
            g.fillRect (plot.getX(), yForDb (-24.0f), plot.getWidth(), 1.0f);
        }

        // Curves: the 4th, 3rd, 2nd pass (faint), then the first pass with a fill
        const int points = juce::jmax (64, (int) plot.getWidth() / 3);
        std::vector<float> db ((size_t) points + 1);
        for (int i = 0; i <= points; ++i)
            db[(size_t) i] = responseDb (hzForX (plot.getX() + plot.getWidth() * (float) i / (float) points));
        auto curve = [&] (float passes)
        {
            juce::Path p;
            for (int i = 0; i <= points; ++i)
            {
                const float x = plot.getX() + plot.getWidth() * (float) i / (float) points;
                const float y = yForDb (db[(size_t) i] * passes);
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            return p;
        };
        {
            juce::Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (plot.expanded (0.0f, 2.0f).toNearestInt());
            const float alphas[] = { 0.0f, 0.0f, 0.42f, 0.28f, 0.17f };
            for (int pass = 4; pass >= 2; --pass)
            {
                g.setColour (accent.withAlpha (alphas[pass]));
                g.strokePath (curve ((float) pass), juce::PathStrokeType (1.2f));
            }
            auto first = curve (1.0f);
            auto fill = first;
            fill.lineTo (plot.getRight(), plot.getBottom() + 2.0f);
            fill.lineTo (plot.getX(), plot.getBottom() + 2.0f);
            fill.closeSubPath();
            g.setColour (accent.withAlpha (0.12f));
            g.fillPath (fill);
            g.setColour (accent);
            g.strokePath (first, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Handles
        for (auto h : { Handle::lowCut, Handle::highCut, Handle::tone })
        {
            const auto p = handlePosition (h);
            const bool active = hover == h || drag == h;
            const float r = active ? 7.0f : 5.5f;
            g.setColour (theme::display);
            g.fillEllipse (p.x - r - 2.0f, p.y - r - 2.0f, 2.0f * r + 4.0f, 2.0f * r + 4.0f);
            g.setColour (h == Handle::tone ? theme::textOnDark : accent);
            if (h == Handle::tone)
            {
                g.drawEllipse (p.x - r, p.y - r, 2.0f * r, 2.0f * r, 1.6f);
                juce::Path arrows;   // up / down hint
                arrows.addTriangle (p.x - 3.0f, p.y - r - 4.0f, p.x + 3.0f, p.y - r - 4.0f, p.x, p.y - r - 8.0f);
                arrows.addTriangle (p.x - 3.0f, p.y + r + 4.0f, p.x + 3.0f, p.y + r + 4.0f, p.x, p.y + r + 8.0f);
                if (active) g.fillPath (arrows);
            }
            else
            {
                g.fillEllipse (p.x - r, p.y - r, 2.0f * r, 2.0f * r);
            }
        }
    }

    void LoopFilterView::mouseMove (const juce::MouseEvent& e)
    {
        const auto h = hitTest (e.position);
        if (h != hover) { hover = h; repaint(); }
        setMouseCursor (h == Handle::tone ? juce::MouseCursor::UpDownResizeCursor
                        : h != Handle::none ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
    }

    void LoopFilterView::mouseExit (const juce::MouseEvent&)
    {
        if (hover != Handle::none && drag == Handle::none) { hover = Handle::none; repaint(); }
    }

    void LoopFilterView::mouseDown (const juce::MouseEvent& e)
    {
        drag = hitTest (e.position);
        if (drag == Handle::none) return;
        dragStart = e.position;
        dragStartValue = ctx.value (idFor (drag));
        attachmentFor (drag).beginGesture();
        repaint();
    }

    void LoopFilterView::mouseDrag (const juce::MouseEvent& e)
    {
        if (drag == Handle::none) return;
        const float fine = e.mods.isShiftDown() ? 0.15f : 1.0f;
        const auto& d = ctx.def (idFor (drag));
        float v = dragStartValue;
        if (drag == Handle::tone)
            v = dragStartValue - (e.position.y - dragStart.y) * fine * tonePercentPerPixel;   // same feel in the short view
        else
            v = hzForX (xForHz (dragStartValue) + (e.position.x - dragStart.x) * fine);
        attachmentFor (drag).setValueAsPartOfGesture (d.clamp (v));
    }

    void LoopFilterView::mouseUp (const juce::MouseEvent&)
    {
        if (drag == Handle::none) return;
        attachmentFor (drag).endGesture();
        drag = Handle::none;
        repaint();
    }

    void LoopFilterView::mouseDoubleClick (const juce::MouseEvent& e)
    {
        const auto h = hitTest (e.position);
        if (h == Handle::none) return;
        auto& a = attachmentFor (h);
        a.beginGesture();
        a.setValueAsPartOfGesture (ctx.def (idFor (h)).defaultValue);
        a.endGesture();
    }

    juce::String LoopFilterView::getTooltip()
    {
        switch (hover)
        {
            case Handle::lowCut:  return "Low Cut in the loop: drag left / right (double-click resets)";
            case Handle::highCut: return "High Cut in the loop: drag left / right (double-click resets)";
            case Handle::tone:    return "Tone: drag up for brighter repeats, down for darker (double-click resets)";
            case Handle::none:
            default:              return "What one pass through the loop does; the faint curves are the next repeats";
        }
    }
}
