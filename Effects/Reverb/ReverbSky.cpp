#include "ReverbSky.h"

namespace lrc::reverb
{
    using namespace lrc::ui;

    namespace
    {
        constexpr float logicalW = 1200.0f, logicalH = 600.0f;
        constexpr int imageDivider = 4;                 // curtains drawn at a quarter of the size
        constexpr float nightOn = 0.54f, nightOff = 0.46f;
        constexpr double nightSeconds = 0.9;           // day <-> night

        juce::Colour c (juce::uint32 argb) { return juce::Colour (argb); }

        // Dusk: the daylight palette at Aurora 50 %, a little rosier
        theme::Palette duskPalette()
        {
            auto p = theme::dayPalette();
            p.background    = c (0xfff1e4db);
            p.surface       = c (0xffece0d6);
            p.surfaceRaised = c (0xfff8f0ea);
            p.surfaceSunken = c (0xffe4d6cb);
            p.textSecondary = c (0xff6a584a);   // a shade darker on the rosier surfaces
            return p;
        }

        // Night: early (just after dusk, blue) and deep (Aurora 100 %). Text is light; the
        // window's background is see-through (the sky behind it is the backdrop), cards
        // and the display let a little of the sky through.
        theme::Palette nightPalette (bool deep)
        {
            theme::Palette p;
            p.background      = c (deep ? 0xff0a1117 : 0xff1c2836).withAlpha (0.0f);
            p.surface         = c (deep ? 0xff111c24 : 0xff22303e).withAlpha (0.72f);
            p.surfaceRaised   = c (deep ? 0xff1a2a33 : 0xff2b3b4a);
            p.surfaceSunken   = c (deep ? 0xff070d12 : 0xff151f2a);
            p.espresso        = c (deep ? 0xff3a535e : 0xff4a6170);
            p.footer          = c (deep ? 0xff060b10 : 0xff121b26).withAlpha (0.8f);
            p.display         = c (deep ? 0xff050a0e : 0xff0f1822).withAlpha (0.42f);
            p.divider         = c (deep ? 0xff34454e : 0xff41525f);
            p.hairline        = c (deep ? 0xff1e2c34 : 0xff2a3846);
            p.textPrimary     = c (0xfff3eee4);
            p.textSecondary   = c (0xffaab8ba);
            p.textOnDark      = c (0xfff7efdf);
            p.textOnDarkDim   = c (0xffbac6c4);
            p.textOnDarkFaint = c (0xff73868b);
            p.motifInk        = c (0xff70472e);
            p.displayGrid     = c (deep ? 0xff16232b : 0xff1d2c38);
            p.displayLine     = c (deep ? 0xff243640 : 0xff2d4150);
            p.meterTrack      = c (deep ? 0xff1c2a33 : 0xff23323f);
            return p;
        }

        float dusk (float aurora)  { return juce::jlimit (0.0f, 1.0f, aurora / 0.5f); }          // 0..1 over the day half
        float depth (float aurora) { return juce::jlimit (0.0f, 1.0f, (aurora - 0.5f) / 0.5f); } // 0..1 over the night half

        juce::Colour opaqueBackground (float aurora, float night)
        {
            const auto day = theme::dayPalette().background.interpolatedWith (duskPalette().background, dusk (aurora));
            const auto dark = c (0xff1c2836).interpolatedWith (c (0xff0a1117), depth (aurora));
            return day.interpolatedWith (dark, night);
        }

        float smooth (float x) { x = juce::jlimit (0.0f, 1.0f, x); return x * x * (3.0f - 2.0f * x); }
    }

    ReverbSky::ReverbSky()
    {
        // Stars: the same sky every time
        juce::Random rnd (0x4e6f72);
        for (int i = 0; i < 90; ++i)
            stars.push_back ({ rnd.nextFloat() * logicalW, rnd.nextFloat() * logicalH, 0.5f + 1.1f * rnd.nextFloat() * rnd.nextFloat(),
                               0.4f + 1.4f * rnd.nextFloat(), rnd.nextFloat() * juce::MathConstants<float>::twoPi, false });
        for (int i = 0; i < 7; ++i)
            stars.push_back ({ 40.0f + rnd.nextFloat() * (logicalW - 80.0f), 10.0f + rnd.nextFloat() * 300.0f, 3.0f + 2.5f * rnd.nextFloat(),
                               0.25f + 0.5f * rnd.nextFloat(), rnd.nextFloat() * juce::MathConstants<float>::twoPi, true });
        curtains = juce::Image (juce::Image::ARGB, (int) logicalW / imageDivider, (int) logicalH / imageDivider, true);
    }

    void ReverbSky::setAurora (float a) noexcept
    {
        a = juce::jlimit (0.0f, 1.0f, a);
        if (a != aurora) dirty = true;
        aurora = a;
        if (! started)
        {
            // The window opens in the light the knob is in, without a fade
            started = true;
            nightTarget = aurora >= 0.5f;
            night = nightTarget ? 1.0f : 0.0f;
        }
        else if (aurora >= nightOn) nightTarget = true;
        else if (aurora <= nightOff) nightTarget = false;
    }

    bool ReverbSky::isChanging() const noexcept { return std::abs (night - (nightTarget ? 1.0f : 0.0f)) > 1.0e-4f; }

    void ReverbSky::settle() noexcept
    {
        const float target = nightTarget ? 1.0f : 0.0f;
        if (night != target) dirty = true;
        night = target;
    }

    void ReverbSky::advance (double dt, float activity, bool frozen, bool motion)
    {
        dt = juce::jlimit (0.0, 0.2, dt);
        if (! motion) { settle(); return; }

        // Day <-> night: a linear phase over nightSeconds, eased where it is used
        const float target = nightTarget ? 1.0f : 0.0f;
        if (night != target)
        {
            const float step = (float) (dt / nightSeconds);
            night = target > night ? juce::jmin (target, night + step) : juce::jmax (target, night - step);
        }

        liveliness += (juce::jlimit (0.0f, 1.0f, activity) - liveliness) * (float) juce::jmin (1.0, dt * 1.5);
        const double speed = frozen ? 0.08 : 0.3 + 1.0 * liveliness;
        time += dt * speed;
        twinkle += dt * (frozen ? 1.6 : 1.0);
        dirty = true;
        frozenNow = frozen;
    }

    theme::Palette ReverbSky::palette() const
    {
        auto day = theme::mixPalettes (theme::dayPalette(), duskPalette(), dusk (aurora));
        day.surface = day.surface.withAlpha (1.0f - 0.4f * dusk (aurora));
        day.background = day.background.withAlpha (1.0f - 0.85f * dusk (aurora));   // the dawn sky through the ivory
        const auto dark = theme::mixPalettes (nightPalette (false), nightPalette (true), depth (aurora));
        return theme::mixPalettes (day, dark, smooth (night));
    }

    juce::Colour ReverbSky::skyColour() const { return opaqueBackground (aurora, smooth (night)); }

    float ReverbSky::curtainStrength() const noexcept
    {
        const float dayStrength = 1.4f * dusk (aurora);
        const float nightStrength = (0.45f + 1.05f * depth (aurora)) * (0.85f + 0.3f * liveliness);
        return juce::jmap (smooth (night), dayStrength, nightStrength);
    }

    void ReverbSky::renderCurtains()
    {
        dirty = false;
        const int w = curtains.getWidth(), h = curtains.getHeight();
        const float strength = curtainStrength();
        const float n = smooth (night), deep = depth (aurora);
        std::vector<float> buf ((size_t) (w * h * 4), 0.0f);   // premultiplied RGBA

        if (strength > 0.002f)
        {
            // By day the curtains are printed in the accents; at night they glow: a pale gold
            // lower edge, aurora green, rose at the top of the rays
            // The higher the knob, the deeper the colours: vivid green, magenta crowns and a
            // violet-magenta curtain of its own in the deepest night
            const float vivid = n * deep;
            const auto edgeCol = theme::mustard.interpolatedWith (c (0xfff6eaa8), 0.5f * n);
            const auto bodyCol = theme::sage.interpolatedWith (c (0xff86dca6), 0.75f * n).interpolatedWith (c (0xff4ee38c), vivid);
            const auto topCol  = theme::terracotta.interpolatedWith (c (0xffe27a9c), 0.6f * n).interpolatedWith (c (0xffd955c8), vivid);
            const auto pinkEdge = c (0xfff2a6d8), pinkBody = c (0xffe05cc0), violetTop = c (0xff8e5ce0);
            const float topStart = 0.6f - 0.2f * vivid;   // the rose/magenta reaches further down the rays
            const float t = (float) time, tw = (float) twinkle;

            struct Ribbon { float base, amp, height, k, speed, phase, gain; bool magenta = false; };
            const Ribbon ribbons[] = {
                { 62.0f, 9.0f, 62.0f, 0.0085f, -0.17f, 2.1f, 0.7f },     // a crown along the header
                { 250.0f, 26.0f, 175.0f, 0.0062f, 0.21f, 0.0f, 1.0f },    // the main curtain, behind the display
                { 470.0f, 20.0f, 120.0f, 0.0050f, 0.13f, 4.0f,           // low, behind the knobs: deep night only
                  0.6f * (1.0f - n) + 0.4f * n * juce::jlimit (0.0f, 1.0f, deep * 2.0f - 0.4f) },
                { 190.0f, 22.0f, 135.0f, 0.0071f, -0.19f, 5.3f,           // magenta, from about 70 % Aurora
                  0.85f * n * std::pow (juce::jlimit (0.0f, 1.0f, deep * 1.6f - 0.3f), 1.2f), true },
            };
            const float heightScale = juce::jmap (n, 0.8f, 0.45f + 0.55f * deep);
            const float headerCap = juce::jmap (n, 0.85f, 0.2f);   // light text over the header stays readable

            for (const auto& rb : ribbons)
            {
                for (int x = 0; x < w; ++x)
                {
                    const float xl = ((float) x + 0.5f) * imageDivider;
                    const float edge = rb.base + rb.amp * std::sin (xl * rb.k + t * rb.speed * 2.3f + rb.phase)
                                     + 0.45f * rb.amp * std::sin (xl * rb.k * 2.7f - t * rb.speed * 3.1f + rb.phase * 1.7f);
                    // folds that brighten and fade along the curtain, and fine rays
                    float fold = 0.5f + 0.5f * std::sin (xl * 0.011f + t * 0.37f + rb.phase) * std::sin (xl * 0.0047f - t * 0.23f);
                    fold = std::pow (juce::jlimit (0.0f, 1.0f, fold), 1.3f);
                    const float rays = 0.72f + 0.28f * std::sin (xl * 0.21f + t * 0.6f + rb.phase) * std::sin (xl * 0.093f - t * 0.31f);
                    float shimmer = 1.0f;
                    if (frozenNow) shimmer += 0.18f * std::sin (tw * 3.0f + xl * 0.05f);
                    const float intensity = strength * rb.gain * fold * rays * shimmer;
                    if (intensity < 0.003f) continue;
                    const float height = rb.height * heightScale * (0.7f + 0.3f * std::sin (xl * 0.017f + t * 0.4f + rb.phase));

                    const int yTop = juce::jmax (0, (int) ((edge - height) / imageDivider));
                    const int yBottom = juce::jmin (h - 1, (int) ((edge + 10.0f) / imageDivider) + 1);
                    for (int y = yTop; y <= yBottom; ++y)
                    {
                        const float yl = ((float) y + 0.5f) * imageDivider;
                        float a; juce::Colour col;
                        if (yl > edge)
                        {
                            a = std::exp (-(yl - edge) / 3.0f);   // a crisp lower edge
                            col = rb.magenta ? pinkEdge : edgeCol;
                        }
                        else
                        {
                            const float v = (edge - yl) / height;  // 0 at the edge, 1 at the top of the rays
                            if (v >= 1.0f) continue;
                            a = std::pow (1.0f - v, 1.5f) * (0.35f + 0.65f * std::exp (-v * 5.0f));
                            if (rb.magenta)
                                col = v < 0.12f ? pinkEdge.interpolatedWith (pinkBody, v / 0.12f)
                                    : v < 0.5f  ? pinkBody
                                                : pinkBody.interpolatedWith (violetTop, (v - 0.5f) / 0.5f);
                            else
                                col = v < 0.12f ? edgeCol.interpolatedWith (bodyCol, v / 0.12f)
                                    : v < topStart ? bodyCol
                                                   : bodyCol.interpolatedWith (topCol, (v - topStart) / (1.0f - topStart));
                        }
                        a = juce::jmin (yl < 64.0f ? headerCap : 0.85f, a * intensity);
                        auto* px = &buf[(size_t) ((y * w + x) * 4)];
                        px[0] = col.getFloatRed() * a + px[0] * (1.0f - a);
                        px[1] = col.getFloatGreen() * a + px[1] * (1.0f - a);
                        px[2] = col.getFloatBlue() * a + px[2] * (1.0f - a);
                        px[3] = a + px[3] * (1.0f - a);
                    }
                }
            }
        }

        juce::Image::BitmapData data (curtains, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const auto* px = &buf[(size_t) ((y * w + x) * 4)];
                const float a = px[3];
                data.setPixelColour (x, y, a > 1.0e-4f ? juce::Colour::fromFloatRGBA (px[0] / a, px[1] / a, px[2] / a, a)
                                                       : juce::Colours::transparentBlack);
            }
    }

    void ReverbSky::paint (juce::Graphics& g, juce::Rectangle<float> area, bool withStars)
    {
        if (dirty) renderCurtains();
        const float n = smooth (night);

        // The sky: flat in daylight, darker towards the top at night
        const auto base = opaqueBackground (aurora, n);
        if (n > 0.001f)
            g.setGradientFill (juce::ColourGradient (base.interpolatedWith (juce::Colour (0xff04080c), 0.55f * n), area.getX(), area.getY(),
                                                     base, area.getX(), area.getBottom(), false));
        else
            g.setColour (base);
        g.fillRect (area);

        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.drawImage (curtains, area, juce::RectanglePlacement::stretchToFit);

        // Stars, twinkling
        if (withStars && n > 0.01f)
        {
            const float sx = area.getWidth() / logicalW, sy = area.getHeight() / logicalH;
            const float bright = n * (0.55f + 0.45f * depth (aurora));
            for (const auto& s : stars)
            {
                const float tw = 0.55f + 0.45f * std::sin ((float) twinkle * s.rate + s.phase);
                const float x = area.getX() + s.x * sx, y = area.getY() + s.y * sy;
                if (s.sparkle)
                {
                    g.setColour (theme::mustard.interpolatedWith (juce::Colours::white, 0.5f).withAlpha (bright * tw * 0.9f));
                    const float r = s.size * (0.8f + 0.2f * tw);
                    juce::Path p;
                    p.startNewSubPath (x, y - r);
                    p.quadraticTo (x, y, x + r, y);
                    p.quadraticTo (x, y, x, y + r);
                    p.quadraticTo (x, y, x - r, y);
                    p.quadraticTo (x, y, x, y - r);
                    p.closeSubPath();
                    g.fillPath (p);
                }
                else
                {
                    g.setColour (juce::Colour (0xfff7efdf).withAlpha (bright * tw * 0.8f));
                    g.fillEllipse (x - s.size * 0.5f, y - s.size * 0.5f, s.size, s.size);
                }
            }
        }
    }
}
