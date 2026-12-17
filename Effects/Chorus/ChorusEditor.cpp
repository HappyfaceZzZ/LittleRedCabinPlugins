#include "ChorusEditor.h"

namespace lrc::chorus
{
    using namespace lrc::ui;

    ChorusEditor::ChorusEditor (const EffectUiContext& c, const VisualState& visuals)
        : ctx (c),
          visualizer (visuals, false),
          column (c, ids::algorithm, "KRUSNING", theme::sage, pictures::modes(),
                  [&visuals, last = std::uint32_t (0), idle = 0] () mutable
                  {
                      // the picture breathes with the wet signal while audio runs
                      const auto counter = visuals.blockCounter.load (std::memory_order_relaxed);
                      idle = counter != last ? 0 : idle + 1;
                      last = counter;
                      if (idle > 10 || visuals.bypassed.load (std::memory_order_relaxed)) return 0.0f;
                      return 0.35f + 0.65f * visuals.mix.load (std::memory_order_relaxed);
                  }),
          active (c, ids::bypass, theme::sage, true),
          dimensionButtons (c),
          sync (c, ids::sync, theme::sage),
          band (c, theme::sage)
    {
        addAndMakeVisible (column);
        addAndMakeVisible (band);
        addAndMakeVisible (visualizer);
        addAndMakeVisible (active);
        addChildComponent (dimensionButtons);
        addAndMakeVisible (algorithmLock);
        addChildComponent (back);
        active.setTooltip ("Effect on / off (click-free bypass)");

        for (auto* id : { ids::rate, ids::depth, ids::delay, ids::feedback, ids::spread, ids::mix })
        {
            mainKnobs.push_back (std::make_unique<RotaryKnob> (ctx, id, theme::sage));
            addAndMakeVisible (*mainKnobs.back());
        }
        for (auto* id : { ids::lowCut, ids::highCut, ids::drift, ids::phase, ids::color, ids::division })
        {
            advancedKnobs.push_back (std::make_unique<RotaryKnob> (ctx, id, theme::sage));
            advancedKnobs.back()->setLabelFontSize (11.0f);
            addChildComponent (*advancedKnobs.back());
        }
        addChildComponent (sync);

        // While synced, the Rate knob shows the division
        getKnob (ids::rate).setValueTextOverride ([this]
        {
            if (ctx.value (ids::sync) >= 0.5f)
                return juce::String (divisions[juce::jlimit (0, numDivisions - 1, (int) ctx.value (ids::division))].name);
            return juce::String (ctx.def (ids::rate).format (ctx.value (ids::rate)));
        });

        algorithmLock.setClickingTogglesState (false);
        algorithmLock.onClick = [this]
        {
            if (ctx.locks != nullptr) ctx.locks->setLocked (ids::algorithm, ! ctx.locks->isLocked (ids::algorithm));
            refreshStates();
        };
        back.onClick = [] {};

        refreshStates();
        startTimerHz (12);
        setSize (logicalWidth, logicalHeight);
    }

    ChorusEditor::~ChorusEditor() { stopTimer(); }

    RotaryKnob& ChorusEditor::getKnob (const std::string& id)
    {
        for (auto& k : mainKnobs) if (k->getParameterId() == id) return *k;
        for (auto& k : advancedKnobs) if (k->getParameterId() == id) return *k;
        jassertfalse;
        return *mainKnobs.front();
    }

    void ChorusEditor::setBackAction (std::function<void()> f)
    {
        hasBack = f != nullptr;
        back.onClick = std::move (f);
        back.setVisible (hasBack);
        column.setHasBack (hasBack);
        resized();
        repaint();
    }

    void ChorusEditor::setAdvancedOpen (bool open)
    {
        if (open == advancedOpen) return;
        advancedOpen = open;
        for (auto& k : advancedKnobs) k->setVisible (open);
        sync.setVisible (open);
        resized();
        repaint();
    }

    void ChorusEditor::refreshStates()
    {
        const auto algo = (Algorithm) juce::jlimit (0, 2, (int) ctx.value (ids::algorithm));
        const bool synced = ctx.value (ids::sync) >= 0.5f;
        const int buttons = dimensionButtonMask ([this] (int i) { return ctx.value (registry()[i].id); });
        for (auto* list : { &mainKnobs, &advancedKnobs })
            for (auto& k : *list)
            {
                const int index = registry().indexOf (k->getParameterId());
                bool enabled = isRelevant (index, algo, buttons);
                if (k->getParameterId() == ids::division) enabled = enabled && synced;
                if (k->isEnabled() != enabled) k->setEnabled (enabled);
            }
        if (const bool s = isRelevant (pSync, algo, buttons); sync.isEnabled() != s) sync.setEnabled (s);

        // Dimension: the unit's buttons 1-4 sit under the Dimension picture
        const bool showButtons = algo == Algorithm::dimension;
        if (dimensionButtons.isVisible() != showButtons) dimensionButtons.setVisible (showButtons);
        getKnob (ids::rate).repaint();
        const bool locked = ctx.locks != nullptr && ctx.locks->isLocked (ids::algorithm);
        algorithmLock.setIcon (locked ? icons::Icon::lockClosed : icons::Icon::lockOpen);
        algorithmLock.setToggleState (locked, juce::dontSendNotification);
        algorithmLock.setTooltip (locked ? "Algorithm locked: Randomize keeps it" : "Lock the algorithm when randomizing");
        for (auto& k : mainKnobs) k->repaint();
    }

    void ChorusEditor::resized()
    {
        auto r = getLocalBounds().withTrimmedTop (12);
        // The mode column on the left; the editor's own controls sit in its areas
        column.setBounds (r.removeFromLeft (20 + ui::ModeColumn::preferredWidth).withTrimmedLeft (20).withTrimmedBottom (6));
        const auto at = [this] (juce::Rectangle<int> a) { return a + column.getPosition(); };
        if (hasBack) back.setBounds (at (column.getBackArea()));
        active.setBounds (at (column.getSwitchArea()));
        algorithmLock.setBounds (at (column.getLockArea()));
        dimensionButtons.setBounds (at (column.getExtraArea()));

        auto body = r.withTrimmedLeft (20).withTrimmedRight (20);
        const int vizHeight = advancedOpen ? 124 : 234;
        visualizer.setBounds (body.removeFromTop (vizHeight));
        body.removeFromTop (10);
        // The controls sit on a tinted plate in the product colour (like the website's
        // colour plates), the band strip and knobs inset on it
        plateArea = body.withTrimmedBottom (6);
        body = body.reduced (14, 0).withTrimmedTop (10);
        band.setBounds (body.removeFromTop (34));

        if (advancedOpen)
        {
            body.removeFromTop (6);
            advancedArea = body.removeFromTop (108);
            auto row = advancedArea.reduced (2, 4).withTrimmedTop (12);   // room for the caption
            const int syncW = 96;
            auto syncArea = row.removeFromRight (syncW);
            const int w = row.getWidth() / (int) advancedKnobs.size();
            for (auto& k : advancedKnobs) k->setBounds (row.removeFromLeft (w).reduced (2, 0));
            syncLabel = syncArea.removeFromBottom (24);
            sync.setBounds (syncArea.withSizeKeepingCentre (52, 24).translated (0, -6));
        }
        else
        {
            advancedArea = {};
        }

        body.removeFromTop (advancedOpen ? 4 : 12);
        auto knobs = body.withTrimmedBottom (12);
        const int w = knobs.getWidth() / (int) mainKnobs.size();
        for (auto& k : mainKnobs) k->setBounds (knobs.removeFromLeft (w).reduced (10, 0));
    }

    void ChorusEditor::paint (juce::Graphics& g)
    {
        g.fillAll (theme::background);

        // Product plate: sage-tinted, with a large Krusning pool printed into its corner
        {
            const auto plate = plateArea.toFloat();
            g.setColour (theme::background.interpolatedWith (theme::sage, 0.30f));
            g.fillRoundedRectangle (plate, theme::cardRadius);
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (plate, theme::cardRadius);
            g.reduceClipRegion (clip);
            // printed faintly, half off the plate, so labels stay easy to read
            g.beginTransparencyLayer (0.30f);
            motifs::pool (g, motifs::place (plate.getRight() - 10.0f, plate.getBottom() + 22.0f, -8.0f, 0.95f),
                          theme::sage.darker (0.2f), theme::mustard, theme::terracotta);
            g.endTransparencyLayer();
        }

        if (advancedOpen)
        {
            g.setColour (theme::background.interpolatedWith (theme::sage, 0.55f));
            g.fillRect ((float) advancedArea.getX() + 24.0f, (float) advancedArea.getBottom() + 2.0f,
                        (float) advancedArea.getWidth() - 48.0f, 1.0f);
            g.setColour (theme::textSecondary);
            g.setFont (theme::caps (10.0f, 0.2f));
            g.drawText ("ADVANCED", advancedArea.withHeight (14).translated (24, 0), juce::Justification::centredLeft, false);
            g.setColour (theme::textPrimary);
            g.setFont (theme::caps (11.0f, 0.16f));
            g.drawText ("SYNC", syncLabel, juce::Justification::centred, false);
        }
    }

    // Leaves resting on the display's corner, as on the website
    void ChorusEditor::paintOverChildren (juce::Graphics& g)
    {
        const auto v = visualizer.getBounds().toFloat();
        motifs::spray (g, v.getRight() - 18.0f, v.getY() + 8.0f, 32.0f, 0.62f, theme::mustard, theme::terracotta, theme::sage);
    }
}
