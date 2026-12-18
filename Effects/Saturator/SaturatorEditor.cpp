#include "SaturatorEditor.h"

namespace lrc::saturator
{
    using namespace lrc::ui;

    SaturatorEditor::SaturatorEditor (const EffectUiContext& c, const VisualState& visuals)
        : ctx (c),
          visualizer (visuals),
          column (c, ids::type, "BRASA", theme::terracotta, pictures::modes(),
                  [&visuals, last = std::uint32_t (0), idle = 0] () mutable
                  {
                      // the picture breathes with the sound while audio runs
                      const auto counter = visuals.blockCounter.load (std::memory_order_relaxed);
                      idle = counter != last ? 0 : idle + 1;
                      last = counter;
                      if (idle > 10 || visuals.bypassed.load (std::memory_order_relaxed)) return 0.0f;
                      return 0.35f + 0.65f * visuals.mix.load (std::memory_order_relaxed);
                  }),
          active (c, ids::bypass, theme::terracotta, true),
          band (c, theme::terracotta)
    {
        addAndMakeVisible (column);
        addAndMakeVisible (band);
        addAndMakeVisible (visualizer);
        addAndMakeVisible (active);
        addAndMakeVisible (typeLock);
        addChildComponent (back);
        active.setTooltip ("Effect on / off (click-free bypass)");

        for (auto* id : { ids::drive, ids::tone, ids::dynamics, ids::mix })
        {
            mainKnobs.push_back (std::make_unique<RotaryKnob> (ctx, id, theme::terracotta));
            addAndMakeVisible (*mainKnobs.back());
        }
        for (auto* id : { ids::lowCut, ids::highCut, ids::bias })
        {
            advancedKnobs.push_back (std::make_unique<RotaryKnob> (ctx, id, theme::terracotta));
            advancedKnobs.back()->setLabelFontSize (10.0f);
            advancedKnobs.back()->setLayout (RotaryKnob::Layout::stacked);
            addChildComponent (*advancedKnobs.back());
        }

        // Words for the ends and the middle of the bipolar knobs
        getKnob (ids::tone).setValueTextOverride ([this]
        {
            const float v = ctx.value (ids::tone);
            if (std::abs (v) < 0.5f) return juce::String ("Flat");
            return juce::String (v < 0 ? "Dark " : "Bright ") + juce::String (juce::roundToInt (std::abs (v))) + "%";
        });
        getKnob (ids::dynamics).setValueTextOverride ([this]
        {
            const float v = ctx.value (ids::dynamics);
            if (std::abs (v) < 0.5f) return juce::String ("Even");
            return juce::String (v < 0 ? "Squash " : "Punch ") + juce::String (juce::roundToInt (std::abs (v))) + "%";
        });
        auto hz = [] (float v)
        {
            if (v < 1000.0f) return juce::String (juce::roundToInt (v)) + " Hz";
            if (v < 9950.0f) return juce::String (v * 0.001f, 1) + " kHz";
            return juce::String (juce::roundToInt (v * 0.001f)) + " kHz";
        };
        getKnob (ids::lowCut).setValueTextOverride ([this, hz]
        {
            const float v = ctx.value (ids::lowCut);
            return v <= 20.5f ? juce::String ("Off") : hz (v);
        });
        getKnob (ids::highCut).setValueTextOverride ([this, hz]
        {
            const float v = ctx.value (ids::highCut);
            return v >= 19950.0f ? juce::String ("Off") : hz (v);
        });

        typeLock.setClickingTogglesState (false);
        typeLock.onClick = [this]
        {
            if (ctx.locks != nullptr) ctx.locks->setLocked (ids::type, ! ctx.locks->isLocked (ids::type));
            refreshStates();
        };
        back.onClick = [] {};

        refreshStates();
        startTimerHz (12);
        setSize (logicalWidth, logicalHeight);
    }

    SaturatorEditor::~SaturatorEditor() { stopTimer(); }

    RotaryKnob& SaturatorEditor::getKnob (const std::string& id)
    {
        for (auto& k : mainKnobs) if (k->getParameterId() == id) return *k;
        for (auto& k : advancedKnobs) if (k->getParameterId() == id) return *k;
        jassertfalse;
        return *mainKnobs.front();
    }

    void SaturatorEditor::setBackAction (std::function<void()> f)
    {
        hasBack = f != nullptr;
        back.onClick = std::move (f);
        back.setVisible (hasBack);
        column.setHasBack (hasBack);
        resized();
        repaint();
    }

    void SaturatorEditor::setAdvancedOpen (bool open)
    {
        if (open == advancedOpen) return;
        advancedOpen = open;
        for (auto& k : advancedKnobs) k->setVisible (open);
        resized();
        repaint();
    }

    void SaturatorEditor::refreshStates()
    {
        const bool locked = ctx.locks != nullptr && ctx.locks->isLocked (ids::type);
        typeLock.setIcon (locked ? icons::Icon::lockClosed : icons::Icon::lockOpen);
        typeLock.setToggleState (locked, juce::dontSendNotification);
        typeLock.setTooltip (locked ? "Type locked: Randomize keeps it" : "Lock the type when randomizing");
        for (auto& k : mainKnobs) k->repaint();
        for (auto& k : advancedKnobs) k->repaint();
    }

    void SaturatorEditor::resized()
    {
        auto r = getLocalBounds().withTrimmedTop (12);
        // The mode column on the left; the editor's own controls sit in its areas
        column.setBounds (r.removeFromLeft (20 + ui::ModeColumn::preferredWidth).withTrimmedLeft (20).withTrimmedBottom (6));
        const auto at = [this] (juce::Rectangle<int> a) { return a + column.getPosition(); };
        if (hasBack) back.setBounds (at (column.getBackArea()));
        active.setBounds (at (column.getSwitchArea()));
        typeLock.setBounds (at (column.getLockArea()));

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
        auto knobs = body.withTrimmedBottom (12).reduced (40, 0);
        const int w = knobs.getWidth() / (int) mainKnobs.size();
        for (auto& k : mainKnobs) k->setBounds (knobs.removeFromLeft (w).reduced (16, 0));
    }

    void SaturatorEditor::paint (juce::Graphics& g)
    {
        g.fillAll (theme::background);

        // Product plate: terracotta-tinted, with the Brasa fire printed into its corner,
        // faintly, standing on the bottom edge and running off the side so labels stay easy to read
        {
            const auto plate = plateArea.toFloat();
            g.setColour (theme::background.interpolatedWith (theme::terracotta, 0.26f));
            g.fillRoundedRectangle (plate, theme::cardRadius);
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (plate, theme::cardRadius);
            g.reduceClipRegion (clip);
            constexpr float scale = 1.7f;
            g.beginTransparencyLayer (0.28f);
            motifs::brasaFire (g, juce::AffineTransform::scale (scale).translated (plate.getRight() - scale * 106.0f,
                                                                                   plate.getBottom() - scale * 84.0f),
                               theme::terracotta.darker (0.3f), theme::terracotta.darker (0.5f), theme::mustard);
            g.endTransparencyLayer();
        }

        if (advancedOpen)
        {
            g.setColour (theme::background.interpolatedWith (theme::terracotta, 0.5f));
            g.fillRect ((float) advancedArea.getX() + 24.0f, (float) advancedArea.getBottom() + 2.0f,
                        (float) advancedArea.getWidth() - 48.0f, 1.0f);
            g.setColour (theme::textSecondary);
            g.setFont (theme::caps (10.0f, 0.2f));
            g.drawText ("ADVANCED", advancedArea.withHeight (14).translated (24, 0), juce::Justification::centredLeft, false);
        }
    }

    // Leaves resting on the display's corner, as on the website
    void SaturatorEditor::paintOverChildren (juce::Graphics& g)
    {
        const auto v = visualizer.getBounds().toFloat();
        motifs::spray (g, v.getRight() - 18.0f, v.getY() + 8.0f, 32.0f, 0.62f, theme::terracotta, theme::mustard, theme::sage);
    }
}
