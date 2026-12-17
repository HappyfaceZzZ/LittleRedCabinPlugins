#pragma once

// Little Red Cabin motifs for L.U.P.P, in the style of the website: flat colour plates
// with irregular edges and ink lines that end in a dot, like a small relief print, plus
// loose leaf "flecks". L.U.P.P's motif is a lens.
//
// The monorepo's Shared/UI/Motifs.h holds the same leaf geometry for the effects;
// L.U.P.P stays standalone, so the shapes are kept here too (same SVG path data as the
// website artwork).

#include <juce_gui_basics/juce_gui_basics.h>
#include "Theme.h"
#include <map>

namespace lupp::motifs
{
    inline const juce::Colour motifInk { 0xff70472e };

    inline const juce::Path& shape (const char* svgPathData)
    {
        static std::map<const char*, juce::Path> cache;   // message thread only
        auto it = cache.find (svgPathData);
        if (it == cache.end())
            it = cache.emplace (svgPathData, juce::Drawable::parseSVGPath (svgPathData)).first;
        return it->second;
    }

    // SVG "translate(x y) rotate(a) scale(s)" inside `parent`
    inline juce::AffineTransform place (float x, float y, float degrees, float scale, const juce::AffineTransform& parent = {})
    {
        return juce::AffineTransform::scale (scale).rotated (juce::degreesToRadians (degrees)).translated (x, y).followedBy (parent);
    }

    inline void strokeScaled (juce::Graphics& g, juce::Path p, float width, const juce::AffineTransform& t, juce::Colour c)
    {
        p.applyTransform (t);
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (width * std::sqrt (std::abs (t.getDeterminant())),
                                               juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    inline void dot (juce::Graphics& g, float x, float y, float r, const juce::AffineTransform& t, juce::Colour c = motifInk)
    {
        juce::Path p;
        p.addEllipse (x - r, y - r, 2.0f * r, 2.0f * r);
        g.setColour (c);
        g.fillPath (p, t);
    }

    inline void fleck (juce::Graphics& g, float x, float y, float degrees, float scale, juce::Colour c,
                       bool vein = false, const juce::AffineTransform& parent = {})
    {
        const auto t = place (x, y, degrees, scale, parent);
        g.setColour (c);
        g.fillPath (shape ("M0 0C-10 -6 -23 -27 -4 -49C9 -42 22 -21 0 0Z"), t);
        if (vein)
        {
            strokeScaled (g, shape ("M0 -3Q-3 -18 -3 -33"), 1.8f, t, motifInk);
            dot (g, -3.0f, -34.0f, 2.4f, t);
        }
    }

    inline void spray (juce::Graphics& g, float x, float y, float degrees, float scale,
                       juce::Colour c1, juce::Colour c2, juce::Colour c3, const juce::AffineTransform& parent = {})
    {
        const auto t = place (x, y, degrees, scale, parent);
        fleck (g, -11.0f, 1.0f, -51.0f, 0.76f, c1, false, t);
        fleck (g, 1.0f, -8.0f, 5.0f, 1.04f, c2, true, t);
        fleck (g, 12.0f, -2.0f, 55.0f, 0.63f, c3, false, t);
    }

    // The lens: two colour plates, an ink rim and 17 lines ending in dots (about 230 units wide)
    inline void lens (juce::Graphics& g, const juce::AffineTransform& t, juce::Colour c1, juce::Colour c2)
    {
        g.setColour (c1);
        g.fillPath (shape ("M-112 -6C-106 -77 -50 -118 20 -111C89 -104 114 -60 111 7C108 76 63 114 -5 112C-72 110 -119 65 -112 -6Z"), t);
        g.setColour (c2);
        g.fillPath (shape ("M-89 3C-91 -48 -59 -92 4 -90C59 -89 90 -53 89 7C88 58 47 93 -10 88Q-89 81 -89 3"), t);
        strokeScaled (g, shape ("M-84 -62C-53 -107 34 -112 76 -67C134 -5 79 110 -6 99Q-78 96 -98 24Q-106 -11 -91 -48"), 2.4f, t, motifInk);
        for (int i = 0; i < 17; ++i)
        {
            const float dx = (float) (i - 8) * 9.4f;
            const float s = std::sin ((float) i * 0.42f + 0.42f);
            const float h = (0.29f + 0.58f * s * s) * std::sqrt (7650.0f - dx * dx);
            juce::Path line;
            line.startNewSubPath (dx, -h);
            line.quadraticTo (dx + 4.0f * std::sin ((float) i), -h + h * 1.6f, dx, h);
            strokeScaled (g, line, 2.3f, t, motifInk);
            dot (g, dx, -h, 3.5f, t);
            dot (g, dx, h, 3.0f, t);
        }
    }

    // L.U.P.P's emblem: the lens on a dark tile (150 x 100 units, like the website's cards)
    inline void luppEmblem (juce::Graphics& g, juce::Rectangle<float> r, float cornerRadius = 4.0f)
    {
        const float s = juce::jmin (r.getWidth() / 150.0f, r.getHeight() / 100.0f);
        const auto tile = juce::Rectangle<float> (150.0f * s, 100.0f * s).withCentre (r.getCentre());
        g.setColour (theme::background);
        g.fillRoundedRectangle (tile, cornerRadius);
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (tile.getSmallestIntegerContainer());
        const auto t = juce::AffineTransform::scale (s).translated (tile.getX(), tile.getY());
        lens (g, place (73.0f, 51.0f, 22.0f, 0.355f, t), theme::ref, theme::ochre);
        fleck (g, 111.0f, 35.0f, 38.0f, 0.44f, theme::mix, false, t);
        fleck (g, 117.0f, 40.0f, 74.0f, 0.32f, theme::ochre, false, t);
    }
}
