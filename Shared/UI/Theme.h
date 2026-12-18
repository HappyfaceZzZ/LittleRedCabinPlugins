#pragma once

// Little Red Cabin design system: colour tokens, typography and the shared
// LookAndFeel used by every effect UI (and later by FLORA).
//
// Scandinavian 60s/70s graphic design: warm ivory surfaces, espresso displays,
// sage / terracotta / mustard accents, flat shapes, hairlines, small radii.
// No gradients, shadows or textures. Components never hard-code colours: they use
// these tokens (and an effect accent, see accentFor()).

#include <juce_gui_basics/juce_gui_basics.h>
#include "LrcFonts.h"
#include "LrcBrand.h"
#include <map>

namespace lrc::ui::theme
{
    // --- Palette -----------------------------------------------------------------------
    // The colours that set the light: surfaces, text and display details. The accents
    // below never change. Every effect paints in the daylight palette; an effect may
    // change the current palette for its own window (Norrsken turns night with its
    // Aurora knob): its window applies its palette at the start of every paint pass,
    // on the message thread, so each window paints in its own colours.
    struct Palette
    {
        // Surfaces
        juce::Colour background, surface, surfaceRaised, surfaceSunken;
        juce::Colour espresso;     // knobs, selected keys
        juce::Colour footer;       // the footer bar (espresso in daylight)
        juce::Colour display;      // visualization background
        juce::Colour divider, hairline;
        // Text
        juce::Colour textPrimary, textSecondary, textOnDark, textOnDarkDim, textOnDarkFaint;
        // Details
        juce::Colour motifInk, displayGrid, displayLine, meterTrack;
    };

    inline Palette dayPalette()
    {
        return {
            juce::Colour (0xfff7efdf),   // background: warm ivory
            juce::Colour (0xfff2e8d6),   // surface: secondary surface
            juce::Colour (0xfffbf6ec),   // surfaceRaised: keys, cards
            juce::Colour (0xffeadfca),   // surfaceSunken: value boxes, tracks
            juce::Colour (0xff38231c),   // espresso: knobs, selected keys
            juce::Colour (0xff38231c),   // footer
            juce::Colour (0xff352019),   // display
            juce::Colour (0xffb9aa96),   // divider
            juce::Colour (0xffd8c9b2),   // hairline: lighter dividers on ivory
            juce::Colour (0xff35231c),   // textPrimary: on ivory  (contrast 13:1)
            juce::Colour (0xff756354),   // textSecondary: on ivory  (contrast 5.3:1)
            juce::Colour (0xfff7efdf),   // textOnDark: on espresso
            juce::Colour (0xffc8b49e),   // textOnDarkDim: on espresso (contrast 7:1)
            juce::Colour (0xff8c7464),   // textOnDarkFaint: axis labels, grid text
            juce::Colour (0xff70472e),   // motifInk: ink lines inside the linocut motifs
            juce::Colour (0xff4b3329),   // displayGrid
            juce::Colour (0xff5d4337),   // displayLine
            juce::Colour (0xff4a3128),   // meterTrack
        };
    }

    // --- Surfaces (the current palette) --------------------------------------------------
    inline juce::Colour background       = dayPalette().background;
    inline juce::Colour surface          = dayPalette().surface;
    inline juce::Colour surfaceRaised    = dayPalette().surfaceRaised;
    inline juce::Colour surfaceSunken    = dayPalette().surfaceSunken;
    inline juce::Colour espresso         = dayPalette().espresso;
    inline juce::Colour footer           = dayPalette().footer;
    inline juce::Colour display          = dayPalette().display;
    inline juce::Colour divider          = dayPalette().divider;
    inline juce::Colour hairline         = dayPalette().hairline;

    // --- Text ---------------------------------------------------------------------------
    inline juce::Colour textPrimary      = dayPalette().textPrimary;
    inline juce::Colour textSecondary    = dayPalette().textSecondary;
    inline juce::Colour textOnDark       = dayPalette().textOnDark;
    inline juce::Colour textOnDarkDim    = dayPalette().textOnDarkDim;
    inline juce::Colour textOnDarkFaint  = dayPalette().textOnDarkFaint;

    // --- Accents (never change) ---------------------------------------------------------
    // (the website palette: sage, coral and gold)
    inline const juce::Colour sage       { 0xffa1bd96 };
    inline const juce::Colour terracotta { 0xffdf7959 };
    inline const juce::Colour mustard    { 0xffe9bf60 };

    inline juce::Colour motifInk         = dayPalette().motifInk;
    // Display details
    inline juce::Colour displayGrid      = dayPalette().displayGrid;
    inline juce::Colour displayLine      = dayPalette().displayLine;
    inline juce::Colour meterTrack       = dayPalette().meterTrack;

    // Makes `p` the current palette (message thread, at the start of a paint pass).
    inline void applyPalette (const Palette& p)
    {
        background = p.background; surface = p.surface; surfaceRaised = p.surfaceRaised; surfaceSunken = p.surfaceSunken;
        espresso = p.espresso; footer = p.footer; display = p.display; divider = p.divider; hairline = p.hairline;
        textPrimary = p.textPrimary; textSecondary = p.textSecondary; textOnDark = p.textOnDark;
        textOnDarkDim = p.textOnDarkDim; textOnDarkFaint = p.textOnDarkFaint;
        motifInk = p.motifInk; displayGrid = p.displayGrid; displayLine = p.displayLine; meterTrack = p.meterTrack;
    }

    // Between two palettes. Text never blends (a half-way text colour can vanish into a
    // half-way surface): it switches at the half-way point.
    inline Palette mixPalettes (const Palette& a, const Palette& b, float t)
    {
        t = juce::jlimit (0.0f, 1.0f, t);
        const auto m = [t] (juce::Colour x, juce::Colour y) { return x.interpolatedWith (y, t); };
        const auto& text = t < 0.5f ? a : b;
        return { m (a.background, b.background), m (a.surface, b.surface), m (a.surfaceRaised, b.surfaceRaised),
                 m (a.surfaceSunken, b.surfaceSunken), m (a.espresso, b.espresso), m (a.footer, b.footer),
                 m (a.display, b.display), m (a.divider, b.divider), m (a.hairline, b.hairline),
                 text.textPrimary, text.textSecondary, text.textOnDark, text.textOnDarkDim, text.textOnDarkFaint,
                 m (a.motifInk, b.motifInk), m (a.displayGrid, b.displayGrid), m (a.displayLine, b.displayLine),
                 m (a.meterTrack, b.meterTrack) };
    }

    // WCAG contrast ratio of two opaque colours (1 .. 21)
    inline float contrast (juce::Colour a, juce::Colour b)
    {
        const auto lum = [] (juce::Colour c)
        {
            const auto lin = [] (float v) { return v <= 0.04045f ? v / 12.92f : std::pow ((v + 0.055f) / 1.055f, 2.4f); };
            return 0.2126f * lin (c.getFloatRed()) + 0.7152f * lin (c.getFloatGreen()) + 0.0722f * lin (c.getFloatBlue());
        };
        const float la = lum (a), lb = lum (b);
        return (juce::jmax (la, lb) + 0.05f) / (juce::jmin (la, lb) + 0.05f);
    }

    inline constexpr float radius = 3.0f;        // keys, value boxes
    inline constexpr float cardRadius = 8.0f;    // compact modules, displays
    inline constexpr float disabledAlpha = 0.38f;

    enum class EffectType { chorus, reverb, delay, saturation, compressor, width, preamp, equalizer };

    inline juce::Colour accentFor (EffectType t)
    {
        switch (t)
        {
            case EffectType::reverb:     case EffectType::saturation: case EffectType::preamp: return terracotta;
            case EffectType::delay:      case EffectType::compressor:                           return mustard;
            case EffectType::equalizer:                                                         return sage;
            case EffectType::chorus:     case EffectType::width:
            default:                                                                            return sage;
        }
    }

    // Shades of an accent for several overlapping curves (voices) on a dark display.
    inline juce::Colour accentShade (juce::Colour accent, int index, int count)
    {
        if (count <= 1) return accent;
        const float t = (float) index / (float) (count - 1);              // 0..1
        return accent.withMultipliedBrightness (1.12f - 0.30f * t)
                     .withMultipliedSaturation (0.85f + 0.35f * t);
    }

    // --- Typography --------------------------------------------------------------------
    // Inter for text (geometric, clean), JetBrains Mono for every number, DM Sans Bold for
    // product names (tight, like the website headlines).
    inline juce::Typeface::Ptr typeface (int which)
    {
        static juce::Typeface::Ptr faces[] = {
            juce::Typeface::createSystemTypefaceFor (LrcFonts::InterRegular_otf, (size_t) LrcFonts::InterRegular_otfSize),
            juce::Typeface::createSystemTypefaceFor (LrcFonts::InterMedium_otf, (size_t) LrcFonts::InterMedium_otfSize),
            juce::Typeface::createSystemTypefaceFor (LrcFonts::InterSemiBold_otf, (size_t) LrcFonts::InterSemiBold_otfSize),
            juce::Typeface::createSystemTypefaceFor (LrcFonts::JetBrainsMonoRegular_ttf, (size_t) LrcFonts::JetBrainsMonoRegular_ttfSize),
            juce::Typeface::createSystemTypefaceFor (LrcFonts::JetBrainsMonoBold_ttf, (size_t) LrcFonts::JetBrainsMonoBold_ttfSize),
            juce::Typeface::createSystemTypefaceFor (LrcFonts::DMSansRegular_ttf, (size_t) LrcFonts::DMSansRegular_ttfSize),
            juce::Typeface::createSystemTypefaceFor (LrcFonts::DMSansBold_ttf, (size_t) LrcFonts::DMSansBold_ttfSize),
        };
        return faces[juce::jlimit (0, 6, which)];
    }
    inline juce::Font text (float size)     { return juce::Font (juce::FontOptions().withTypeface (typeface (0)).withHeight (size)); }
    inline juce::Font medium (float size)   { return juce::Font (juce::FontOptions().withTypeface (typeface (1)).withHeight (size)); }
    inline juce::Font semibold (float size) { return juce::Font (juce::FontOptions().withTypeface (typeface (2)).withHeight (size)); }
    inline juce::Font mono (float size, bool bold = false)
    {
        return juce::Font (juce::FontOptions().withTypeface (typeface (bold ? 4 : 3)).withHeight (size));
    }
    // Letter-spaced capitals: labels, keys, titles (like printing on a front panel)
    inline juce::Font caps (float size, float tracking = 0.16f, bool bold = true)
    {
        return juce::Font (juce::FontOptions().withTypeface (typeface (bold ? 2 : 1)).withHeight (size).withKerningFactor (tracking));
    }
    // Product names and headlines: DM Sans Bold, set tight (negative tracking)
    inline juce::Font headline (float size, float tracking = -0.04f)
    {
        return juce::Font (juce::FontOptions().withTypeface (typeface (6)).withHeight (size).withKerningFactor (tracking));
    }
    inline float textWidth (const juce::Font& f, const juce::String& s)
    {
        return juce::GlyphArrangement::getStringWidth (f, s);
    }

    // --- Shapes --------------------------------------------------------------------------
    inline juce::Path keyShape (juce::Rectangle<float> r, bool joinedLeft = false, bool joinedRight = false)
    {
        juce::Path p;
        p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), radius, radius,
                               ! joinedLeft, ! joinedRight, ! joinedLeft, ! joinedRight);
        return p;
    }

    // A flat key: outlined ivory when off, solid espresso when on.
    inline void drawKey (juce::Graphics& g, juce::Rectangle<float> r, bool on, bool hover, bool down,
                         bool joinedLeft = false, bool joinedRight = false)
    {
        r = r.reduced (0.5f);
        auto fill = on ? espresso : surfaceRaised;
        if (hover) fill = on ? espresso.brighter (0.15f) : surface;
        if (down)  fill = on ? espresso.brighter (0.25f) : surfaceSunken;
        const auto shape = keyShape (r, joinedLeft, joinedRight);
        g.setColour (fill);
        g.fillPath (shape);
        g.setColour (on ? espresso : textPrimary.withAlpha (0.55f));
        g.strokePath (shape, juce::PathStrokeType (1.0f));
    }

    // Little Red Cabin brand artwork, stored black on transparent so it takes any colour
    // (espresso on light surfaces, ivory on dark). ImageCache keeps the decoded images.
    inline juce::Image brandWordmark() { return juce::ImageCache::getFromMemory (LrcBrand::lrcwordmark_png, LrcBrand::lrcwordmark_pngSize); }
    inline juce::Image brandIcon()     { return juce::ImageCache::getFromMemory (LrcBrand::lrcicon_png, LrcBrand::lrcicon_pngSize); }

    inline void drawBrandImage (juce::Graphics& g, const juce::Image& img, juce::Rectangle<float> r, juce::Colour colour,
                                juce::Justification placement = juce::Justification::centred)
    {
        g.setColour (colour);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        const auto flags = placement.testFlags (juce::Justification::left) ? juce::RectanglePlacement::xLeft | juce::RectanglePlacement::onlyReduceInSize
                                                                         : juce::RectanglePlacement::centred;
        g.drawImage (img, r, juce::RectanglePlacement (flags | juce::RectanglePlacement::yMid), true);   // true: alpha filled with colour
    }
    // The Little Red Cabin logo (Logo B, 394 x 200 units): three leaves around the cabin
    // in their own colours, and "LITTLE RED CABIN" in `textColour` (espresso on light
    // surfaces, ivory on dark). One parsed copy per text colour (message thread only).
    inline void drawBrandLogo (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour textColour,
                               juce::RectanglePlacement placement = juce::RectanglePlacement::centred)
    {
        static std::map<juce::uint32, std::unique_ptr<juce::Drawable>> cache;
        auto& logo = cache[textColour.getARGB()];
        if (logo == nullptr)
        {
            logo = juce::Drawable::createFromImageData (LrcBrand::lrclogo_svg, LrcBrand::lrclogo_svgSize);
            if (logo == nullptr) return;
            logo->replaceColour (juce::Colour (0xff352019), textColour);   // the SVG's text colour
        }
        logo->drawWithin (g, r, placement, 1.0f);
    }
    // Width of the logo at a given height
    inline float brandLogoWidth (float height) { return height * 394.0f / 200.0f; }

    // Icon + hand-lettered "Little Red Cabin"
    inline void drawWordmark (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour)
    {
        drawBrandImage (g, brandWordmark(), r, colour, juce::Justification::centredLeft);
    }
    // The framed cabin on its own (small places, FLORA modules, app icons)
    inline void drawBrandIcon (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour colour)
    {
        drawBrandImage (g, brandIcon(), r, colour);
    }

    // Shared LookAndFeel: popup menus and tooltips on espresso, text editors on ivory.
    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel()
        {
            setColour (juce::ResizableWindow::backgroundColourId, background);
            setColour (juce::PopupMenu::backgroundColourId, espresso);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, display.brighter (0.25f));
            setColour (juce::PopupMenu::textColourId, textOnDark);
            setColour (juce::PopupMenu::highlightedTextColourId, textOnDark);
            setColour (juce::PopupMenu::headerTextColourId, textOnDarkDim);
            setColour (juce::TooltipWindow::backgroundColourId, espresso);
            setColour (juce::TooltipWindow::textColourId, textOnDark);
            setColour (juce::TooltipWindow::outlineColourId, espresso);
            setColour (juce::TextEditor::backgroundColourId, surfaceRaised);
            setColour (juce::TextEditor::textColourId, textPrimary);
            setColour (juce::TextEditor::highlightColourId, sage.withAlpha (0.45f));
            setColour (juce::TextEditor::highlightedTextColourId, textPrimary);
            setColour (juce::TextEditor::outlineColourId, espresso);
            setColour (juce::TextEditor::focusedOutlineColourId, espresso);
            setColour (juce::CaretComponent::caretColourId, textPrimary);
            setColour (juce::AlertWindow::backgroundColourId, background);
            setColour (juce::AlertWindow::textColourId, textPrimary);
            setColour (juce::AlertWindow::outlineColourId, espresso);
            setColour (juce::TextButton::buttonColourId, surfaceRaised);
            setColour (juce::TextButton::buttonOnColourId, espresso);
            setColour (juce::TextButton::textColourOffId, textPrimary);
            setColour (juce::TextButton::textColourOnId, textOnDark);
            setColour (juce::Label::textColourId, textPrimary);
        }

        juce::Font getPopupMenuFont() override { return text (14.0f); }
        juce::Font getTextButtonFont (juce::TextButton&, int h) override { return caps (juce::jmin (12.0f, (float) h * 0.45f), 0.1f, false); }
        juce::Font getAlertWindowMessageFont() override { return text (14.0f); }
        juce::Font getAlertWindowTitleFont() override { return caps (14.0f); }
        juce::Font getLabelFont (juce::Label&) override { return text (13.0f); }

        void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hover, bool down) override
        {
            drawKey (g, b.getLocalBounds().toFloat(), b.getToggleState(), hover, down,
                     b.isConnectedOnLeft(), b.isConnectedOnRight());
        }

        void drawTooltip (juce::Graphics& g, const juce::String& tip, int w, int h) override
        {
            g.setColour (espresso);
            g.fillRoundedRectangle (0, 0, (float) w, (float) h, radius);
            g.setColour (textOnDark);
            g.setFont (text (13.0f));
            g.drawFittedText (tip, juce::Rectangle<int> (w, h).reduced (10, 6), juce::Justification::centredLeft, 4);
        }

        juce::Rectangle<int> getTooltipBounds (const juce::String& tip, juce::Point<int> pos, juce::Rectangle<int> parent) override
        {
            const auto f = text (13.0f);
            const int w = (int) juce::jmin (320.0f, textWidth (f, tip) + 22.0f);
            const int lines = (int) std::ceil ((textWidth (f, tip) + 22.0f) / 320.0f);
            const int h = 12 + 17 * juce::jmax (1, lines);
            return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 12,
                                         pos.y > parent.getCentreY() ? pos.y - (h + 8) : pos.y + 16, w, h)
                       .constrainedWithin (parent);
        }

        void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
        {
            g.fillAll (espresso);
            juce::ignoreUnused (w, h);
        }
    };
}
