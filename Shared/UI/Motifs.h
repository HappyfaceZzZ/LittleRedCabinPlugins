#pragma once

// Little Red Cabin product motifs, in the style of the website: flat colour plates
// with irregular edges and ink lines that end in a dot, like a small relief print,
// plus loose leaf "flecks" in sage, coral and gold.
//
// Shapes are kept as SVG path data (the same geometry as the website artwork) and
// drawn with transforms, so they are sharp at any size. MotifEmblem is the one
// component: an emblem that breathes slowly while sound passes through the effect.

#include <juce_gui_basics/juce_gui_basics.h>
#include "Theme.h"
#include <map>

namespace lrc::ui::motifs
{
    // Parsed once per shape (message thread only)
    inline const juce::Path& shape (const char* svgPathData)
    {
        static std::map<const char*, juce::Path> cache;
        auto it = cache.find (svgPathData);
        if (it == cache.end())
            it = cache.emplace (svgPathData, juce::Drawable::parseSVGPath (svgPathData)).first;
        return it->second;
    }

    // SVG "translate(x y) rotate(a) scale(s)" as an AffineTransform, applied inside `parent`
    inline juce::AffineTransform place (float x, float y, float degrees, float scale,
                                        const juce::AffineTransform& parent = {})
    {
        return juce::AffineTransform::scale (scale)
                   .rotated (juce::degreesToRadians (degrees))
                   .translated (x, y)
                   .followedBy (parent);
    }

    inline void paint (juce::Graphics& g, const char* d, juce::Colour c, const juce::AffineTransform& t)
    {
        g.setColour (c);
        g.fillPath (shape (d), t);
    }

    // An ink line (round caps); the width scales with the transform like an SVG stroke
    inline void ink (juce::Graphics& g, const char* d, float width, const juce::AffineTransform& t,
                     juce::Colour c = theme::motifInk)
    {
        juce::Path p (shape (d));
        p.applyTransform (t);
        const float scale = std::sqrt (std::abs (t.getDeterminant()));
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (width * scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    inline void dot (juce::Graphics& g, float x, float y, float r, const juce::AffineTransform& t,
                     juce::Colour c = theme::motifInk)
    {
        juce::Path p;
        p.addEllipse (x - r, y - r, 2.0f * r, 2.0f * r);
        g.setColour (c);
        g.fillPath (p, t);
    }

    // One leaf; with `vein`, an ink vein ending in a dot
    inline void fleck (juce::Graphics& g, float x, float y, float degrees, float scale, juce::Colour c,
                       bool vein = false, const juce::AffineTransform& parent = {})
    {
        const auto t = place (x, y, degrees, scale, parent);
        paint (g, "M0 0C-10 -6 -23 -27 -4 -49C9 -42 22 -21 0 0Z", c, t);
        if (vein)
        {
            ink (g, "M0 -3Q-3 -18 -3 -33", 1.8f, t);
            dot (g, -3.0f, -34.0f, 2.4f, t);
        }
    }

    // Three leaves fanning out from one point
    inline void spray (juce::Graphics& g, float x, float y, float degrees, float scale,
                       juce::Colour c1, juce::Colour c2, juce::Colour c3, const juce::AffineTransform& parent = {})
    {
        const auto t = place (x, y, degrees, scale, parent);
        fleck (g, -11.0f, 1.0f, -51.0f, 0.76f, c1, false, t);
        fleck (g, 1.0f, -8.0f, 5.0f, 1.04f, c2, true, t);
        fleck (g, 12.0f, -2.0f, 55.0f, 0.63f, c3, false, t);
    }

    // Krusning: nested colour pools with ink ripples (about 350 x 150 units around 0,0).
    // `tide` (-1..1) and `swell` (0..1) make it breathe with the sound, as on the website.
    inline void pool (juce::Graphics& g, const juce::AffineTransform& t, juce::Colour c1, juce::Colour c2, juce::Colour c3,
                      float tide = 0.0f, float swell = 0.0f)
    {
        const auto breathe = juce::AffineTransform::scale (1.0f + 0.026f * tide * swell, 1.0f + 0.075f * tide * swell)
                                 .followedBy (t);
        paint (g, "M-174 4C-176 -39 -92 -74 -20 -74C55 -74 155 -61 170 -9C186 45 93 71 27 75C-52 82 -168 61 -174 4Z", c1, breathe);
        paint (g, "M-138 1C-135 -38 -57 -60 8 -58C73 -55 142 -47 145 -5C148 31 89 53 4 57C-78 61 -142 35 -138 1Z", c2, breathe);
        paint (g, "M-96 5C-104 -24 -50 -42 9 -41C55 -40 109 -28 107 -3C105 21 59 40 4 38C-54 36 -90 25 -96 5Z", c3, breathe);
        paint (g, "M-67 4C-66 -14 -31 -26 6 -26C48 -25 79 -16 74 1C67 21 7 28 -30 20C-52 16 -66 12 -67 4Z", c1, breathe);
        paint (g, "M-27 4C-26 -6 -7 -12 7 -11Q42 -9 36 2C25 13 -25 12 -27 4Z", theme::motifInk, breathe);
        ink (g, "M-155 14C-177 -30 -91 -62 -35 -64C34 -67 140 -59 157 -13C167 16 127 40 88 51", 2.15f, breathe);
        ink (g, "M-148 23C-110 65 -9 69 60 58", 2.5f, breathe);
        ink (g, "M-96 -32C-48 -57 72 -55 111 -27C146 -3 111 33 46 43C-2 51 -107 44 -117 9Q-125 -9 -106 -23", 2.05f, breathe);
        ink (g, "M-79 9C-93 -21 -16 -37 36 -30C81 -23 107 -3 72 16C44 34 -43 34 -71 15", 2.1f, breathe);
        dot (g, -155.0f, 14.0f, 3.8f, breathe);
        dot (g, 88.0f, 51.0f, 3.3f, breathe);
        dot (g, -96.0f, -32.0f, 3.6f, breathe);
        dot (g, 60.0f, 58.0f, 3.4f, breathe);
    }

    // The product emblem: the motif on a dark tile (150 x 100 units, like the website's
    // plugin cards), fitted into `r`.
    inline void krusningEmblem (juce::Graphics& g, juce::Rectangle<float> r, float tide = 0.0f, float swell = 0.0f,
                                float cornerRadius = 4.0f)
    {
        const float s = juce::jmin (r.getWidth() / 150.0f, r.getHeight() / 100.0f);
        const auto tile = juce::Rectangle<float> (150.0f * s, 100.0f * s).withCentre (r.getCentre());
        g.setColour (theme::display);
        g.fillRoundedRectangle (tile, cornerRadius);

        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (tile.getSmallestIntegerContainer());
        const auto t = juce::AffineTransform::scale (s).translated (tile.getX(), tile.getY());
        pool (g, place (74.0f, 58.0f, -6.0f, 0.36f, t), theme::sage, theme::mustard, theme::terracotta, tide, swell);
        const float sway = 4.0f * tide * swell;   // the leaves sway a little with the sound
        fleck (g, 71.0f, 28.0f, -27.0f + sway, 0.37f, theme::mustard, false, t);
        fleck (g, 79.0f, 24.0f, 28.0f - sway, 0.26f, theme::terracotta, false, t);
        fleck (g, 60.0f, 29.0f, -56.0f + sway, 0.24f, theme::sage, false, t);
    }

    // Eko: a spruce and its echoes (the chosen artwork, Shared/Resources/brand/source/Eko).
    // One tree in local units (base centre at 0,0, about 58 wide and 62 tall), copied
    // smaller and fainter to the right. Ink lines stay full strength, as in the print.
    // `lineScale` keeps the ink as thick as on the big tree when a copy is drawn smaller
    // (1 / its scale), as in the print.
    inline void spruce (juce::Graphics& g, const juce::AffineTransform& t, juce::Colour plate, float lineScale = 1.0f)
    {
        const float w = 1.45f * lineScale, r = 1.75f * lineScale;
        paint (g, "M0 -62Q-5 -56 -10 -46Q-15 -36 -21 -32L-13 -32C-15 -27 -20 -21 -25 -16L-16 -17Q-19 -10 -29 -2"
                  "C-19 -1 -14 1 -2 0C8 1 20 -1 29 -3Q21 -8 16 -17L24 -16Q16 -25 12 -33L19 -32C11 -41 10 -52 0 -62Z", plate, t);
        ink (g, "M0 -47C-2 -33 2 -17 0 4", w, t);
        ink (g, "M-13 -13Q-12 -6 0 -4Q10 -6 13 -13", w, t);
        ink (g, "M-11 -28Q-9 -19 0 -16Q9 -20 11 -28", w, t);
        ink (g, "M-6 -38Q-5 -31 0 -29Q5 -32 6 -38", w, t);
        for (auto [x, y] : { std::pair { 0.0f, -47.0f }, { 0.0f, 4.0f }, { -13.0f, -13.0f }, { 13.0f, -13.0f },
                             { -11.0f, -28.0f }, { 11.0f, -28.0f }, { -6.0f, -38.0f }, { 6.0f, -38.0f } })
            dot (g, x, y, r, t);
    }

    // The three trees of the emblem in its 150 x 100 units: the source and two echoes,
    // each smaller and faded toward the dark tile. `tide` / `swell` sway the echoes a
    // little (a wider swing for the farther ones) and bring the faint ones up with the sound.
    inline void ekoTrees (juce::Graphics& g, const juce::AffineTransform& t, juce::Colour plate,
                          juce::Colour fadeTo, float tide = 0.0f, float swell = 0.0f)
    {
        struct Copy { float x, y, scale, fade; };
        const Copy copies[] = { { 124.0f, 80.16f, 0.48f, 0.46f }, { 90.0f, 79.08f, 0.74f, 0.23f }, { 42.0f, 77.0f, 1.0f, 0.0f } };
        for (int k = 0; k < 3; ++k)
        {
            const auto& c = copies[k];
            const float far = (float) (2 - k);   // 2, 1, 0
            const float sway = 1.6f * far * tide * swell;
            const float fade = c.fade * (1.0f - 0.35f * swell * (0.5f + 0.5f * tide));
            spruce (g, place (c.x, c.y, sway, c.scale, t), plate.interpolatedWith (fadeTo, fade), 1.0f / c.scale);
        }
    }

    // The Eko emblem: the trees on a dark tile (150 x 100 units), two leaves in the air
    inline void ekoEmblem (juce::Graphics& g, juce::Rectangle<float> r, float tide = 0.0f, float swell = 0.0f,
                           float cornerRadius = 4.0f)
    {
        const float s = juce::jmin (r.getWidth() / 150.0f, r.getHeight() / 100.0f);
        const auto tile = juce::Rectangle<float> (150.0f * s, 100.0f * s).withCentre (r.getCentre());
        g.setColour (theme::display);
        g.fillRoundedRectangle (tile, cornerRadius);

        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (tile.getSmallestIntegerContainer());
        const auto t = juce::AffineTransform::scale (s).translated (tile.getX(), tile.getY());
        ekoTrees (g, t, theme::mustard, theme::display, tide, swell);
        const float sway = 4.0f * tide * swell;
        const auto leafA = juce::AffineTransform::rotation (juce::degreesToRadians (sway), 75.0f, 30.0f).followedBy (t);
        const auto leafB = juce::AffineTransform::rotation (juce::degreesToRadians (-sway), 84.0f, 28.0f).followedBy (t);
        paint (g, "M71 37Q64 22 79 15Q83 29 71 37Z", theme::terracotta, leafA);
        paint (g, "M77 32Q85 19 96 25Q92 35 77 32Z", theme::sage, leafB);
    }

    // Brasa: a fire (the chosen artwork, Shared/Resources/brand/source/Brasa) in the
    // emblem's 150 x 100 units: an outer flame with a darker base, a gold core, a small
    // inner tongue and ink lines, standing on about (76, 88). `tide` / `swell` make the
    // flames flicker a little taller and narrower with the sound, rooted at the base.
    inline void brasaFire (juce::Graphics& g, const juce::AffineTransform& t, juce::Colour outer,
                           juce::Colour base, juce::Colour core, float tide = 0.0f, float swell = 0.0f)
    {
        const float k = tide * swell;
        const auto flick = juce::AffineTransform::scale (1.0f - 0.02f * k, 1.0f + 0.06f * k, 76.0f, 88.0f).followedBy (t);
        const auto inner = juce::AffineTransform::scale (1.0f - 0.03f * k, 1.0f - 0.08f * k, 76.0f, 88.0f).followedBy (t);
        paint (g, "M76 88C38 88 25 64 35 33Q40 52 50 51C47 31 69 28 70 10C91 17 96 34 92 45C101 45 108 34 109 26"
                  "C127 56 116 88 76 88Z", outer, flick);
        paint (g, "M35 33C22 76 51 89 76 88C110 88 124 64 116 42C114 73 91 75 78 76Q40 80 35 33Z", base, t);
        paint (g, "M75 85C52 85 48 64 59 51Q60 59 66 60C64 48 78 41 77 31C95 46 83 56 93 58L99 50C106 67 96 85 75 85Z",
               core, inner);
        paint (g, "M76 85C63 84 69 68 78 58Q79 66 84 73C88 80 82 85 76 85Z", outer, inner);
        ink (g, "M42 54C47 73 59 79 72 82", 1.45f, flick);
        ink (g, "M59 42Q55 57 68 69", 1.45f, flick);
        ink (g, "M79 78C81 64 63 50 76 26", 1.45f, flick);
        ink (g, "M86 80Q110 70 109 46", 1.45f, flick);
        ink (g, "M85 69Q93 66 95 60", 1.45f, flick);
        for (auto [x, y] : { std::pair { 42.0f, 54.0f }, { 72.0f, 82.0f }, { 59.0f, 42.0f }, { 68.0f, 69.0f }, { 79.0f, 78.0f },
                             { 76.0f, 26.0f }, { 86.0f, 80.0f }, { 109.0f, 46.0f }, { 85.0f, 69.0f }, { 95.0f, 60.0f } })
            dot (g, x, y, 1.75f, flick);
    }

    // The Brasa emblem: the fire on a dark tile (150 x 100 units), two embers in the air
    inline void brasaEmblem (juce::Graphics& g, juce::Rectangle<float> r, float tide = 0.0f, float swell = 0.0f,
                             float cornerRadius = 4.0f)
    {
        const float s = juce::jmin (r.getWidth() / 150.0f, r.getHeight() / 100.0f);
        const auto tile = juce::Rectangle<float> (150.0f * s, 100.0f * s).withCentre (r.getCentre());
        g.setColour (theme::display);
        g.fillRoundedRectangle (tile, cornerRadius);

        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (tile.getSmallestIntegerContainer());
        const auto t = juce::AffineTransform::scale (s).translated (tile.getX(), tile.getY());
        brasaFire (g, t, theme::terracotta, juce::Colour (0xffb85f45), theme::mustard, tide, swell);   // base: the artwork's dark terracotta
        const float rise = -2.0f * swell * (0.5f + 0.5f * tide);   // the embers lift a little with the sound
        paint (g, "M50 34C43.79 35.6 36.17 29.95 37.4 19.93C44.22 17.9 51.66 24.6 50 34Z", theme::mustard,
               juce::AffineTransform::translation (0.0f, rise).followedBy (t));
        paint (g, "M54 26C49.22 23.71 47.4 16.09 53.5 10.4C58.89 12.74 60.05 20.93 54 26Z", theme::terracotta,
               juce::AffineTransform::translation (0.0f, 1.5f * rise).followedBy (t));
    }

    // Norrsken: a northern-lights curtain (the chosen artwork, Shared/Resources/brand/source/
    // Norrsken) in the emblem's 150 x 100 units: a terracotta crown, a sage body and a gold
    // lower edge with ink rays ending in dots, and two stars above. `tide` / `swell` make the
    // curtain ripple and stretch a little with the sound, and the stars twinkle.
    inline void norrskenAurora (juce::Graphics& g, const juce::AffineTransform& t, juce::Colour crown,
                                juce::Colour body, juce::Colour edge, float tide = 0.0f, float swell = 0.0f)
    {
        const float k = tide * swell;
        const auto wave = juce::AffineTransform::shear (0.05f * k, 0.0f).translated (-0.05f * k * 80.0f, 0.0f)
                              .followedBy (juce::AffineTransform::scale (1.0f, 1.0f + 0.05f * swell, 75.0f, 82.0f)).followedBy (t);
        paint (g, "M16 82C30 36 51 24 74 37Q94 51 127 13C122 38 102 73 79 74Q33 62 16 82Z", crown, wave);
        paint (g, "M16 82C31 46 41 34 61 41C89 51 91 66 127 13Q126 40 135 50C111 50 108 86 83 84Q25 62 16 82Z", body, wave);
        paint (g, "M16 82C36 54 74 88 93 71Q119 45 135 50C113 51 104 89 78 85Q28 71 16 82Z", edge, wave);
        ink (g, "M29 73Q42 57 43 47", 1.45f, wave);
        ink (g, "M44 70Q55 56 56 45", 1.45f, wave);
        ink (g, "M59 74Q68 62 70 50", 1.45f, wave);
        ink (g, "M75 78Q86 63 86 55", 1.45f, wave);
        ink (g, "M93 75Q102 54 103 47", 1.45f, wave);
        ink (g, "M112 59Q119 42 118 34", 1.45f, wave);
        for (auto [x, y] : { std::pair { 29.0f, 73.0f }, { 43.0f, 47.0f }, { 44.0f, 70.0f }, { 56.0f, 45.0f },
                             { 59.0f, 74.0f }, { 70.0f, 50.0f }, { 75.0f, 78.0f }, { 86.0f, 55.0f },
                             { 93.0f, 75.0f }, { 103.0f, 47.0f }, { 112.0f, 59.0f }, { 118.0f, 34.0f } })
            dot (g, x, y, 1.75f, wave);
        const float twinkle = 1.0f + 0.12f * swell * (0.5f + 0.5f * tide);
        paint (g, "M84 11.03Q85.14 20.72 93.69 23Q85.71 24.14 84 34.97Q82.29 24.71 74.31 23Q82.29 21.29 84 11.03Z",
               edge, juce::AffineTransform::scale (twinkle, twinkle, 84.0f, 23.0f).followedBy (t));
        paint (g, "M70 12.91Q70.58 17.84 74.93 19Q70.87 19.58 70 25.09Q69.13 19.87 65.07 19Q69.13 18.13 70 12.91Z",
               body, juce::AffineTransform::scale (2.0f - twinkle, 2.0f - twinkle, 70.0f, 19.0f).followedBy (t));
    }

    // The Norrsken emblem: the aurora curtain and two stars on a dark tile (150 x 100 units)
    inline void norrskenEmblem (juce::Graphics& g, juce::Rectangle<float> r, float tide = 0.0f, float swell = 0.0f,
                                float cornerRadius = 4.0f)
    {
        const float s = juce::jmin (r.getWidth() / 150.0f, r.getHeight() / 100.0f);
        const auto tile = juce::Rectangle<float> (150.0f * s, 100.0f * s).withCentre (r.getCentre());
        g.setColour (theme::display);
        g.fillRoundedRectangle (tile, cornerRadius);

        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (tile.getSmallestIntegerContainer());
        const auto t = juce::AffineTransform::scale (s).translated (tile.getX(), tile.getY());
        norrskenAurora (g, t, theme::terracotta, theme::sage, theme::mustard, tide, swell);
    }

    // Mode pictures (ModeColumn) are drawn in 200 x 200 units; this fits them into `r`
    inline juce::AffineTransform fitSquare (juce::Rectangle<float> r)
    {
        const float s = juce::jmin (r.getWidth(), r.getHeight()) / 200.0f;
        return juce::AffineTransform::scale (s).translated (r.getCentreX() - 100.0f * s, r.getCentreY() - 100.0f * s);
    }

    // An emblem tile as a component. It breathes while `activity` (0..1, read on the
    // message thread, e.g. mix while audio runs) is above zero, at about 30 fps, and
    // is still otherwise (no repaints when nothing moves).
    class MotifEmblem : public juce::Component, private juce::Timer
    {
    public:
        using Painter = std::function<void (juce::Graphics&, juce::Rectangle<float>, float tide, float swell)>;

        MotifEmblem (Painter p, std::function<float()> activitySource)
            : painter (std::move (p)), activity (std::move (activitySource))
        {
            setInterceptsMouseClicks (false, false);
            startTimerHz (30);
        }

        void paint (juce::Graphics& g) override { painter (g, getLocalBounds().toFloat(), std::sin (phase), swell); }

    private:
        void timerCallback() override
        {
            const float dt = 1.0f / 30.0f;
            const float target = juce::jlimit (0.0f, 1.0f, activity ? activity() : 0.0f);
            // gentle attack, longer tail (as on the website)
            const float tau = target > swell ? 0.25f : 0.8f;
            const float before = swell;
            swell += (target - swell) * (1.0f - std::exp (-dt / tau));
            if (swell < 1.0e-3f && target <= 0.0f) swell = 0.0f;
            if (swell > 0.0f) phase += dt * 0.85f * juce::MathConstants<float>::twoPi / 3.0f;
            if (swell > 0.0f || before > 0.0f) repaint();
        }

        Painter painter;
        std::function<float()> activity;
        float phase = 0.0f, swell = 0.0f;
    };
}
