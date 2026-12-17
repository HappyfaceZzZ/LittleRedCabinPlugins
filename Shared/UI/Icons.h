#pragma once

// Line icons drawn as paths (they scale cleanly at any display scale). Stroke width
// follows the icon size so they match the hairline style.

#include <juce_gui_basics/juce_gui_basics.h>

namespace lrc::ui::icons
{
    enum class Icon { undo, redo, gear, lockClosed, lockOpen, dice, chevronLeft, chevronRight, chevronDown,
                      chevronUp, grip, expand, save, plus };

    inline void draw (juce::Graphics& g, Icon icon, juce::Rectangle<float> r, juce::Colour c)
    {
        const float s = juce::jmin (r.getWidth(), r.getHeight());
        r = r.withSizeKeepingCentre (s, s);
        const float sw = juce::jmax (1.2f, s * 0.085f);
        const juce::PathStrokeType stroke (sw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        auto P = [&] (float x, float y) { return juce::Point<float> (r.getX() + x * s, r.getY() + y * s); };
        g.setColour (c);
        juce::Path p;

        switch (icon)
        {
            case Icon::undo:
            case Icon::redo:
            {
                const bool redo = icon == Icon::redo;
                auto X = [&] (float x) { return redo ? 1.0f - x : x; };
                p.startNewSubPath (P (X (0.30f), 0.30f));
                p.lineTo (P (X (0.62f), 0.30f));
                p.cubicTo (P (X (0.88f), 0.30f), P (X (0.88f), 0.78f), P (X (0.62f), 0.78f));
                p.lineTo (P (X (0.40f), 0.78f));
                p.startNewSubPath (P (X (0.42f), 0.14f));
                p.lineTo (P (X (0.26f), 0.30f));
                p.lineTo (P (X (0.42f), 0.46f));
                g.strokePath (p, stroke);
                return;
            }
            case Icon::gear:
            {
                const auto ctr = r.getCentre();
                const float ro = s * 0.44f, ri = s * 0.33f;
                for (int i = 0; i < 16; ++i)
                {
                    const float a0 = juce::MathConstants<float>::twoPi * (float) i / 16.0f;
                    const float rad = (i % 2 == 0) ? ro : ri;
                    const float a1 = a0 + juce::MathConstants<float>::twoPi / 16.0f;
                    const juce::Point<float> q0 (ctr.x + rad * std::sin (a0), ctr.y - rad * std::cos (a0));
                    const juce::Point<float> q1 (ctr.x + rad * std::sin (a1), ctr.y - rad * std::cos (a1));
                    if (i == 0) p.startNewSubPath (q0); else p.lineTo (q0);
                    p.lineTo (q1);
                }
                p.closeSubPath();
                g.strokePath (p, juce::PathStrokeType (sw, juce::PathStrokeType::mitered));
                g.drawEllipse (juce::Rectangle<float> (s * 0.28f, s * 0.28f).withCentre (ctr), sw);
                return;
            }
            case Icon::lockClosed:
            case Icon::lockOpen:
            {
                g.drawRoundedRectangle (juce::Rectangle<float> (P (0.22f, 0.46f), P (0.78f, 0.90f)), s * 0.06f, sw);
                const float lift = icon == Icon::lockOpen ? 0.12f : 0.0f;
                p.startNewSubPath (P (0.33f, 0.46f - lift));
                p.lineTo (P (0.33f, 0.30f - lift));
                p.cubicTo (P (0.33f, 0.06f - lift), P (0.67f, 0.06f - lift), P (0.67f, 0.30f - lift));
                if (icon == Icon::lockClosed) p.lineTo (P (0.67f, 0.46f));
                g.strokePath (p, stroke);
                return;
            }
            case Icon::dice:
            {
                g.drawRoundedRectangle (juce::Rectangle<float> (P (0.12f, 0.12f), P (0.88f, 0.88f)), s * 0.12f, sw);
                const float d = s * 0.11f;
                for (auto pt : { P (0.33f, 0.33f), P (0.67f, 0.33f), P (0.5f, 0.5f), P (0.33f, 0.67f), P (0.67f, 0.67f) })
                    g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (pt));
                return;
            }
            case Icon::chevronLeft:  p.startNewSubPath (P (0.62f, 0.2f)); p.lineTo (P (0.34f, 0.5f)); p.lineTo (P (0.62f, 0.8f)); break;
            case Icon::chevronRight: p.startNewSubPath (P (0.38f, 0.2f)); p.lineTo (P (0.66f, 0.5f)); p.lineTo (P (0.38f, 0.8f)); break;
            case Icon::chevronDown:  p.startNewSubPath (P (0.2f, 0.38f)); p.lineTo (P (0.5f, 0.66f)); p.lineTo (P (0.8f, 0.38f)); break;
            case Icon::chevronUp:    p.startNewSubPath (P (0.2f, 0.62f)); p.lineTo (P (0.5f, 0.34f)); p.lineTo (P (0.8f, 0.62f)); break;
            case Icon::expand:
                p.startNewSubPath (P (0.56f, 0.18f)); p.lineTo (P (0.82f, 0.18f)); p.lineTo (P (0.82f, 0.44f));
                p.startNewSubPath (P (0.82f, 0.18f)); p.lineTo (P (0.52f, 0.48f));
                p.startNewSubPath (P (0.44f, 0.82f)); p.lineTo (P (0.18f, 0.82f)); p.lineTo (P (0.18f, 0.56f));
                p.startNewSubPath (P (0.18f, 0.82f)); p.lineTo (P (0.48f, 0.52f));
                break;
            case Icon::grip:
            {
                const float d = s * 0.12f;
                for (int row = 0; row < 3; ++row)
                    for (int col = 0; col < 2; ++col)
                        g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (P (0.36f + 0.28f * (float) col, 0.22f + 0.28f * (float) row)));
                return;
            }
            case Icon::save:
                p.startNewSubPath (P (0.5f, 0.14f)); p.lineTo (P (0.5f, 0.62f));
                p.startNewSubPath (P (0.30f, 0.44f)); p.lineTo (P (0.5f, 0.64f)); p.lineTo (P (0.70f, 0.44f));
                p.startNewSubPath (P (0.18f, 0.70f)); p.lineTo (P (0.18f, 0.86f)); p.lineTo (P (0.82f, 0.86f)); p.lineTo (P (0.82f, 0.70f));
                break;
            case Icon::plus:
                p.startNewSubPath (P (0.5f, 0.2f)); p.lineTo (P (0.5f, 0.8f));
                p.startNewSubPath (P (0.2f, 0.5f)); p.lineTo (P (0.8f, 0.5f));
                break;
        }
        g.strokePath (p, stroke);
    }
}
