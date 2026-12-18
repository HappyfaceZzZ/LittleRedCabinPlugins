#include "ReverbEditor.h"

namespace lrc::reverb
{
    using namespace lrc::ui;

    ReverbEditor::ReverbEditor (const EffectUiContext& c, const VisualState& visuals)
        : ctx (c),
          visualizer (visuals),
          column (c, ids::mode, "NORRSKEN", theme::sage, pictures::modes(),
                  [&visuals, last = std::uint32_t (0), idle = 0] () mutable
                  {
                      // the picture breathes with the sound while audio runs
                      const auto counter = visuals.blockCounter.load (std::memory_order_relaxed);
                      idle = counter != last ? 0 : idle + 1;
                      last = counter;
                      if (idle > 10 || visuals.bypassed.load (std::memory_order_relaxed)) return 0.0f;
                      return 0.35f + 0.65f * visuals.mix.load (std::memory_order_relaxed);
                  }),
          active (c, ids::bypass, theme::sage, true),
          freeze (c, ids::freeze, theme::sage),
          band (c, theme::sage)
    {
        addAndMakeVisible (column);
        addAndMakeVisible (band);
        addAndMakeVisible (visualizer);
        addAndMakeVisible (active);
        addAndMakeVisible (freeze);   // a performance switch: always at hand under the picture
        addAndMakeVisible (modeLock);
        addChildComponent (back);
        active.setTooltip ("Effect on / off (click-free bypass)");
        freeze.setTooltip ("Freeze: hold the tail, ignore new input; it keeps shimmering");

        for (auto* id : { ids::decay, ids::size, ids::glow, ids::air, ids::mix })
        {
            mainKnobs.push_back (std::make_unique<RotaryKnob> (ctx, id, theme::sage));
            addAndMakeVisible (*mainKnobs.back());
        }
        for (auto* id : { ids::preDelay, ids::lowCut, ids::duck })
        {
            advancedKnobs.push_back (std::make_unique<RotaryKnob> (ctx, id, theme::sage));
            advancedKnobs.back()->setLabelFontSize (10.0f);
            advancedKnobs.back()->setLayout (RotaryKnob::Layout::stacked);
            addChildComponent (*advancedKnobs.back());
        }

        const auto pct = [] (float v) { return juce::String (juce::roundToInt (v)) + "%"; };
        getKnob (ids::decay).setValueTextOverride ([this]
        {
            if (ctx.value (ids::freeze) >= 0.5f) return juce::String ("Frozen");
            const float v = ctx.value (ids::decay);
            return juce::String (v, v < 10.0f ? 1 : 0) + " s";
        });
        // Aurora names what it does to the sound in the current mode (it also turns the
        // window towards night, see ReverbSky)
        getKnob (ids::glow).setValueTextOverride ([this, pct]
        {
            const float v = ctx.value (ids::glow), g = v * 0.01f;
            switch ((Mode) juce::jlimit (0, numModes - 1, (int) ctx.value (ids::mode)))
            {
                case Mode::shimmer: return "Glitter " + pct (v);
                case Mode::bloom:   return "Opens " + juce::String (0.15f + 2.35f * std::pow (g, 1.2f), 1) + " s";
                case Mode::cloud:   return "Haze " + pct (v);
                case Mode::chorale: return "Choir " + pct (v);
                case Mode::swell:   return "Fade " + juce::String (0.1f + 2.4f * std::pow (g, 1.3f), 1) + " s";
                case Mode::echo:    return "Echoes " + pct (v);
                default:            return pct (v);
            }
        });
        getKnob (ids::air).setValueTextOverride ([this, pct]
        {
            const float v = ctx.value (ids::air);
            if (std::abs (v) < 0.5f) return juce::String ("Even");
            return (v < 0 ? "Warm " : "Air ") + pct (std::abs (v));
        });
        getKnob (ids::lowCut).setValueTextOverride ([this]
        {
            const float v = ctx.value (ids::lowCut);
            if (v <= 20.5f) return juce::String ("Off");
            return v < 1000.0f ? juce::String (juce::roundToInt (v)) + " Hz" : juce::String (v * 0.001f, 1) + " kHz";
        });
        getKnob (ids::duck).setValueTextOverride ([this, pct]
        {
            const float v = ctx.value (ids::duck);
            return v < 0.5f ? juce::String ("Off") : pct (v);
        });

        modeLock.setClickingTogglesState (false);
        modeLock.onClick = [this]
        {
            if (ctx.locks != nullptr) ctx.locks->setLocked (ids::mode, ! ctx.locks->isLocked (ids::mode));
            refreshStates();
        };
        back.onClick = [] {};

        refreshStates();
        startTimerHz (12);
        setSize (logicalWidth, logicalHeight);
    }

    ReverbEditor::~ReverbEditor() { stopTimer(); }

    RotaryKnob& ReverbEditor::getKnob (const std::string& id)
    {
        for (auto& k : mainKnobs) if (k->getParameterId() == id) return *k;
        for (auto& k : advancedKnobs) if (k->getParameterId() == id) return *k;
        jassertfalse;
        return *mainKnobs.front();
    }

    void ReverbEditor::setBackAction (std::function<void()> f)
    {
        hasBack = f != nullptr;
        back.onClick = std::move (f);
        back.setVisible (hasBack);
        column.setHasBack (hasBack);
        resized();
        repaint();
    }

    void ReverbEditor::setAdvancedOpen (bool open)
    {
        if (open == advancedOpen) return;
        advancedOpen = open;
        for (auto& k : advancedKnobs) k->setVisible (open);
        resized();
        repaint();
    }

    void ReverbEditor::refreshStates()
    {
        const bool locked = ctx.locks != nullptr && ctx.locks->isLocked (ids::mode);
        modeLock.setIcon (locked ? icons::Icon::lockClosed : icons::Icon::lockOpen);
        modeLock.setToggleState (locked, juce::dontSendNotification);
        modeLock.setTooltip (locked ? "Mode locked: Randomize keeps it" : "Lock the mode when randomizing");
        for (auto& k : mainKnobs) k->repaint();
        for (auto& k : advancedKnobs) k->repaint();
    }

    void ReverbEditor::resized()
    {
        auto r = getLocalBounds().withTrimmedTop (12);
        // The mode column on the left; the editor's own controls sit in its areas
        column.setBounds (r.removeFromLeft (20 + ui::ModeColumn::preferredWidth).withTrimmedLeft (20).withTrimmedBottom (6));
        const auto at = [this] (juce::Rectangle<int> a) { return a + column.getPosition(); };
        if (hasBack) back.setBounds (at (column.getBackArea()));
        active.setBounds (at (column.getSwitchArea()));
        modeLock.setBounds (at (column.getLockArea()));
        {
            // FREEZE label + switch, centred under the picture
            auto extra = at (column.getExtraArea()).withSizeKeepingCentre (130, 28);
            freeze.setBounds (extra.removeFromRight (46).withSizeKeepingCentre (46, 24));
            freezeLabel = extra.withTrimmedRight (12);
        }

        auto body = r.withTrimmedLeft (20).withTrimmedRight (20);
        const int vizHeight = advancedOpen ? 156 : 234;
        visualizer.setBounds (body.removeFromTop (vizHeight));
        body.removeFromTop (10);
        // The controls sit on a plate in the product colour, the band strip and knobs inset
        plateArea = body.withTrimmedBottom (6);
        body = body.reduced (14, 0).withTrimmedTop (10);
        band.setBounds (body.removeFromTop (34));

        if (advancedOpen)
        {
            body.removeFromTop (6);
            advancedArea = body.removeFromTop (100);
            auto row = advancedArea.reduced (2, 4).withTrimmedTop (12);   // room for the caption
            const int w = row.getWidth() / 6;   // the same rhythm as a six-knob row, from the left
            for (auto& k : advancedKnobs) k->setBounds (row.removeFromLeft (w));
        }
        else
        {
            advancedArea = {};
        }

        body.removeFromTop (advancedOpen ? 4 : 12);
        auto knobs = body.withTrimmedBottom (12).reduced (24, 0);
        const int w = knobs.getWidth() / (int) mainKnobs.size();
        for (auto& k : mainKnobs) k->setBounds (knobs.removeFromLeft (w).reduced (12, 0));
    }

    void ReverbEditor::paint (juce::Graphics& g)
    {
        g.fillAll (theme::background);

        // Product plate: sage-tinted, with the aurora printed into its corner, faintly,
        // running off the side so labels stay easy to read
        {
            const auto plate = plateArea.toFloat();
            // (at night the background is see-through: the plate turns to tinted glass over the sky)
            g.setColour (theme::background.interpolatedWith (theme::sage, 0.3f));
            g.fillRoundedRectangle (plate, theme::cardRadius);
            const bool night = theme::textPrimary.getPerceivedBrightness() > 0.5f;
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (plate, theme::cardRadius);
            g.reduceClipRegion (clip);
            constexpr float scale = 1.7f;
            g.beginTransparencyLayer (night ? 0.45f : 0.2f);
            motifs::norrskenAurora (g, juce::AffineTransform::scale (scale).translated (plate.getRight() - scale * 140.0f,
                                                                                       plate.getBottom() - scale * 92.0f),
                                    night ? theme::terracotta : theme::terracotta.darker (0.2f),
                                    night ? theme::sage : theme::sage.darker (0.3f),
                                    night ? theme::mustard : theme::mustard.darker (0.2f));
            g.endTransparencyLayer();
        }

        if (advancedOpen)
        {
            g.setColour (theme::background.interpolatedWith (theme::sage, 0.6f));
            g.fillRect ((float) advancedArea.getX() + 24.0f, (float) advancedArea.getBottom() + 2.0f,
                        (float) advancedArea.getWidth() - 48.0f, 1.0f);
            g.setColour (theme::textSecondary);
            g.setFont (theme::caps (10.0f, 0.2f));
            g.drawText ("ADVANCED", advancedArea.withHeight (14).translated (24, 0), juce::Justification::centredLeft, false);
        }
    }

    void ReverbEditor::paintOverChildren (juce::Graphics& g)
    {
        // The FREEZE label sits on the mode column, so it is drawn over it
        g.setColour (theme::textPrimary);
        g.setFont (theme::caps (11.0f, 0.16f));
        g.drawText ("FREEZE", freezeLabel, juce::Justification::centredRight, false);

        // Leaves resting on the display's corner, as on the website
        const auto v = visualizer.getBounds().toFloat();
        motifs::spray (g, v.getRight() - 18.0f, v.getY() + 8.0f, 32.0f, 0.62f, theme::sage, theme::mustard, theme::terracotta);
    }
}
