#pragma once

// Little Red Cabin logotype (copy of Shared/UI/Logotype.h in the monorepo; L.U.P.P
// stays standalone, so keep the two in step by hand): geometric, monoline capitals drawn as vector paths
// (only the letters of LITTLE RED CABIN), set in three lines next to the
// hand-drawn cabin icon. Vector, so it is sharp at any size and needs no font
// licence.
//
// Letters are built on centre lines in a unit box (cap height 1) and stroked.

#include <juce_graphics/juce_graphics.h>
#include <vector>

namespace lrc::ui::logotype
{
    struct Style
    {
        float weight = 0.14f;      // stroke width relative to cap height
        float tracking = 0.30f;    // space between letters relative to cap height
        float leading = 0.62f;     // space between lines relative to cap height
        bool justify = false;      // stretch the letter spacing so all lines are equally wide
    };

    struct Glyph { juce::Path path; float width; };

    // Centre-line path of one letter; the cap height runs from y = 0 to y = 1.
    inline Glyph glyph (char c)
    {
        juce::Path p;
        constexpr float pi = juce::MathConstants<float>::pi;
        switch (c)
        {
            case 'L':
                p.startNewSubPath (0, 0); p.lineTo (0, 1); p.lineTo (0.52f, 1);
                return { p, 0.52f };
            case 'I':
                p.startNewSubPath (0, 0); p.lineTo (0, 1);
                return { p, 0.0f };
            case 'T':
                p.startNewSubPath (0, 0); p.lineTo (0.6f, 0);
                p.startNewSubPath (0.3f, 0); p.lineTo (0.3f, 1);
                return { p, 0.6f };
            case 'E':
                p.startNewSubPath (0.52f, 0); p.lineTo (0, 0); p.lineTo (0, 1); p.lineTo (0.52f, 1);
                p.startNewSubPath (0, 0.5f); p.lineTo (0.44f, 0.5f);
                return { p, 0.52f };
            case 'R':
                p.startNewSubPath (0, 1); p.lineTo (0, 0); p.lineTo (0.24f, 0);
                p.addCentredArc (0.24f, 0.26f, 0.26f, 0.26f, 0.0f, 0.0f, pi, false);
                p.lineTo (0, 0.52f);
                p.startNewSubPath (0.24f, 0.52f); p.lineTo (0.58f, 1);
                return { p, 0.58f };
            case 'D':
                p.startNewSubPath (0, 0); p.lineTo (0.16f, 0);
                p.addCentredArc (0.16f, 0.5f, 0.5f, 0.5f, 0.0f, 0.0f, pi, false);
                p.lineTo (0, 1); p.closeSubPath();
                return { p, 0.66f };
            case 'C':
                // Nearly a full circle, open to the right (Futura-style)
                p.addCentredArc (0.5f, 0.5f, 0.5f, 0.5f, 0.0f, pi * 0.5f + 0.78f, pi * 2.5f - 0.78f, true);
                return { p, 0.86f };
            case 'A':
                p.startNewSubPath (0, 1); p.lineTo (0.36f, 0); p.lineTo (0.72f, 1);
                p.startNewSubPath (0.14f, 0.62f); p.lineTo (0.58f, 0.62f);
                return { p, 0.72f };
            case 'B':
                p.startNewSubPath (0, 0.47f); p.lineTo (0, 0); p.lineTo (0.14f, 0);
                p.addCentredArc (0.14f, 0.235f, 0.235f, 0.235f, 0.0f, 0.0f, pi, false);
                p.lineTo (0, 0.47f); p.lineTo (0.16f, 0.47f);
                p.addCentredArc (0.16f, 0.735f, 0.265f, 0.265f, 0.0f, 0.0f, pi, false);
                p.lineTo (0, 1); p.lineTo (0, 0.47f);
                return { p, 0.43f };
            case 'N':
                p.startNewSubPath (0, 1); p.lineTo (0, 0); p.lineTo (0.66f, 1); p.lineTo (0.66f, 0);
                return { p, 0.66f };
            default:
                return { p, 0.4f };
        }
    }

    // Width of a line of text in cap heights (centre lines; the stroke adds weight/2 per side).
    inline float lineWidth (const juce::String& text, const Style& s)
    {
        float w = 0.0f;
        for (int i = 0; i < text.length(); ++i)
            w += glyph ((char) text[i]).width + (i > 0 ? s.tracking + s.weight : 0.0f);
        return w;
    }

    // One line of the logotype: its filled outline and the band it is clipped to, so
    // the mitred points of A and N end flat at the cap height and the baseline.
    struct Line { juce::Path outline; juce::Rectangle<float> band; };

    // The three lines fitted to `height` (top of the first cap to the last baseline,
    // stroke included); origin at the top left.
    inline std::vector<Line> build (float height, const Style& s, float* widthOut = nullptr)
    {
        const juce::StringArray lines { "LITTLE", "RED", "CABIN" };
        const float units = 3.0f + 2.0f * s.leading + s.weight;
        const float scale = height / units;
        const float half = s.weight * 0.5f;

        float widest = 0.0f;
        for (auto& l : lines) widest = juce::jmax (widest, lineWidth (l, s));

        std::vector<Line> out;
        for (int li = 0; li < lines.size(); ++li)
        {
            const auto& text = lines[li];
            float extra = 0.0f;
            if (s.justify && text.length() > 1)
                extra = (widest - lineWidth (text, s)) / (float) (text.length() - 1);

            juce::Path centre;
            float x = 0.0f;
            const float y = (float) li * (1.0f + s.leading);
            for (int i = 0; i < text.length(); ++i)
            {
                if (i > 0) x += s.tracking + s.weight + extra;
                auto g = glyph ((char) text[i]);
                centre.addPath (g.path, juce::AffineTransform::translation (x, y));
                x += g.width;
            }

            Line line;
            juce::PathStrokeType (s.weight, juce::PathStrokeType::mitered, juce::PathStrokeType::square)
                .createStrokedPath (line.outline, centre);
            const auto t = juce::AffineTransform::translation (half, half).scaled (scale);
            line.outline.applyTransform (t);
            line.band = juce::Rectangle<float> (-1.0f, y, widest + s.weight + 2.0f, 1.0f + s.weight).transformedBy (t)
                            .withX (-scale).withWidth ((widest + s.weight + 2.0f) * scale);
            out.push_back (std::move (line));
        }
        if (widthOut != nullptr) *widthOut = (widest + s.weight) * scale;
        return out;
    }

    // Draws the logotype with its top left at `origin`; returns its width.
    inline float draw (juce::Graphics& g, juce::Point<float> origin, float height, const Style& s, juce::Colour colour)
    {
        float width = 0.0f;
        const auto t = juce::AffineTransform::translation (origin);
        g.setColour (colour);
        for (auto& line : build (height, s, &width))
        {
            juce::Graphics::ScopedSaveState state (g);
            g.reduceClipRegion (line.band.transformedBy (t).getSmallestIntegerContainer());
            g.fillPath (line.outline, t);
        }
        return width;
    }
}
