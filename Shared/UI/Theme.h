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
    // --- Surfaces ----------------------------------------------------------------------
    inline const juce::Colour background       { 0xfff7efdf };   // warm ivory
    inline const juce::Colour surface          { 0xfff2e8d6 };   // secondary surface
    inline const juce::Colour surfaceRaised    { 0xfffbf6ec };   // keys, cards
    inline const juce::Colour surfaceSunken    { 0xffeadfca };   // value boxes, tracks
    inline const juce::Colour espresso         { 0xff38231c };   // knobs, selected keys, footer
    inline const juce::Colour display          { 0xff352019 };   // visualization background
    inline const juce::Colour divider          { 0xffb9aa96 };
    inline const juce::Colour hairline         { 0xffd8c9b2 };   // lighter dividers on ivory

    // --- Text ---------------------------------------------------------------------------
    inline const juce::Colour textPrimary      { 0xff35231c };   // on ivory  (contrast 13:1)
    inline const juce::Colour textSecondary    { 0xff756354 };   // on ivory  (contrast 5.3:1)
    inline const juce::Colour textOnDark       { 0xfff7efdf };   // on espresso
    inline const juce::Colour textOnDarkDim    { 0xffc8b49e };   // on espresso (contrast 7:1)
    inline const juce::Colour textOnDarkFaint  { 0xff8c7464 };   // axis labels, grid text

    // --- Accents ------------------------------------------------------------------------
    // (the website palette: sage, coral and gold)
    inline const juce::Colour sage             { 0xffa1bd96 };
    inline const juce::Colour terracotta       { 0xffdf7959 };
    inline const juce::Colour mustard          { 0xffe9bf60 };
    inline const juce::Colour motifInk         { 0xff70472e };   // ink lines inside the linocut motifs

    // Display details
    inline const juce::Colour displayGrid      { 0xff4b3329 };
    inline const juce::Colour displayLine      { 0xff5d4337 };
    inline const juce::Colour meterTrack       { 0xff4a3128 };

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
