#include "DelayEditor.h"

namespace lrc::delay
{
    using namespace lrc::ui;

    DelayEditor::DelayEditor (const EffectUiContext& c, const VisualState& visuals)
        : ctx (c),
          visualizer (visuals, false),
          filterView (c, visuals),
          msControl (c, ids::msMode),
          emblem ([] (juce::Graphics& g, juce::Rectangle<float> r, float tide, float swell)
                   { motifs::ekoEmblem (g, r, tide, swell, 4.0f); },
                   [&visuals, last = std::uint32_t (0), idle = 0] () mutable
                   {
                       // breathes with the wet signal while audio runs
                       const auto counter = visuals.blockCounter.load (std::memory_order_relaxed);
                       idle = counter != last ? 0 : idle + 1;
                       last = counter;
                       if (idle > 10 || visuals.bypassed.load (std::memory_order_relaxed)) return 0.0f;
                       return 0.35f + 0.65f * visuals.mix.load (std::memory_order_relaxed);
                   }),
          active (c, ids::bypass, theme::mustard, true),
          modes (c, ids::algorithm),
          division (c, ids::division, theme::mustard),
          sync (c, ids::sync, theme::mustard),
          freeze (c, ids::freeze, theme::mustard),
          band (c, theme::mustard)
    {
        addAndMakeVisible (band);
        addAndMakeVisible (emblem);
        addAndMakeVisible (visualizer);
        addChildComponent (filterView);
        addAndMakeVisible (tabs);
        visualizer.setLegendTitle ({});   // the tabs show it
        tabs.onSelect = [this] (bool f) { showFilterTab (f); };
        tabs.setTitle ("Display");
        msControl.setGap (4.0f);
        msControl.setFontSize (9.5f);
        addChildComponent (msControl);
        addAndMakeVisible (active);
        addAndMakeVisible (modes);
        addAndMakeVisible (algorithmLock);
        addChildComponent (back);
        active.setTooltip ("Effect on / off (click-free bypass)");
        sync.setTooltip ("Sync the time to the host tempo (the Time knob picks a note value)");
        freeze.setTooltip ("Freeze: hold the repeats, ignore new input");

        for (auto* id : { ids::time, ids::feedback, ids::tone, ids::mod, ids::width, ids::mix })
        {
            mainKnobs.push_back (std::make_unique<RotaryKnob> (ctx, id, theme::mustard));
            addAndMakeVisible (*mainKnobs.back());
        }
        // Advanced: the loop's colour first, then timing and ducking
        for (auto* id : { ids::lowCut, ids::highCut, ids::drive, ids::lofi, ids::shift, ids::diffusion,
                          ids::offset, ids::duck, ids::duckRelease })
        {
            advancedKnobs.push_back (std::make_unique<RotaryKnob> (ctx, id, theme::mustard));
            advancedKnobs.back()->setLabelFontSize (10.0f);
            advancedKnobs.back()->setLayout (RotaryKnob::Layout::stacked);
            addChildComponent (*advancedKnobs.back());
        }
        addChildComponent (division);
        division.setLabel ("TIME");
        addChildComponent (sync);
        addAndMakeVisible (freeze);   // a performance switch: always at hand in the title bar

        // Cut frequencies: short values so the advanced row stays readable
        auto hz = [] (float v)
        {
            if (v < 1000.0f) return juce::String (juce::roundToInt (v)) + " Hz";
            if (v < 9950.0f) return juce::String (v * 0.001f, 1) + " kHz";
            return juce::String (juce::roundToInt (v * 0.001f)) + " kHz";
        };
        getKnob (ids::lowCut).setValueTextOverride ([this, hz] { return hz (ctx.value (ids::lowCut)); });
        getKnob (ids::highCut).setValueTextOverride ([this, hz] { return hz (ctx.value (ids::highCut)); });

        getKnob (ids::shift).setValueTextOverride ([this]
        {
            const float v = ctx.value (ids::shift);
            return std::abs (v) < 0.5f ? juce::String ("Off") : juce::String (ctx.def (ids::shift).format (v));
        });
        getKnob (ids::lofi).setValueTextOverride ([this]
        {
            const float v = ctx.value (ids::lofi);
            return v < 0.5f ? juce::String ("Off") : juce::String (ctx.def (ids::lofi).format (v));
        });

        // Width: the three regions have names
        getKnob (ids::width).setValueTextOverride ([this]
        {
            const float w = ctx.value (ids::width);
            const auto text = juce::String (ctx.def (ids::width).format (w));
            if (w <= 0.5f) return juce::String ("Mono");
            if (w >= 99.5f) return juce::String ("Ping-pong");
            return text;
        });
        // Freeze holds the repeats whatever Feedback says
        getKnob (ids::feedback).setValueTextOverride ([this]
        {
            if (ctx.value (ids::freeze) >= 0.5f) return juce::String ("Frozen");
            return juce::String (ctx.def (ids::feedback).format (ctx.value (ids::feedback)));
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

    DelayEditor::~DelayEditor() { stopTimer(); }

    RotaryKnob& DelayEditor::getKnob (const std::string& id)
    {
        for (auto& k : mainKnobs) if (k->getParameterId() == id) return *k;
        for (auto& k : advancedKnobs) if (k->getParameterId() == id) return *k;
        if (id == ids::division) return division;
        jassertfalse;
        return *mainKnobs.front();
    }

    void DelayEditor::setBackAction (std::function<void()> f)
    {
        hasBack = f != nullptr;
        back.onClick = std::move (f);
        back.setVisible (hasBack);
        resized();
        repaint();
    }

    void DelayEditor::setAdvancedOpen (bool open)
    {
        if (open == advancedOpen) return;
        advancedOpen = open;
        for (auto& k : advancedKnobs) k->setVisible (open);
        sync.setVisible (open);
        msControl.setVisible (open);
        resized();
        repaint();
    }

    void DelayEditor::refreshStates()
    {
        const auto algo = (Algorithm) juce::jlimit (0, numAlgorithms - 1, (int) ctx.value (ids::algorithm));
        for (auto& k : advancedKnobs)
        {
            const int index = registry().indexOf (k->getParameterId());
            bool enabled = isRelevant (index, algo);
            if (k->getParameterId() == ids::duckRelease) enabled = ctx.value (ids::duck) > 0.0f;
            if (k->isEnabled() != enabled) k->setEnabled (enabled);
        }

        // Sync swaps the Time knob for the note value
        const bool synced = ctx.value (ids::sync) >= 0.5f;
        auto& time = getKnob (ids::time);
        if (time.isVisible() == synced)
        {
            time.setVisible (! synced);
            division.setVisible (synced);
        }

        const bool locked = ctx.locks != nullptr && ctx.locks->isLocked (ids::algorithm);
        algorithmLock.setIcon (locked ? icons::Icon::lockClosed : icons::Icon::lockOpen);
        algorithmLock.setToggleState (locked, juce::dontSendNotification);
        algorithmLock.setTooltip (locked ? "Algorithm locked: Randomize keeps it" : "Lock the algorithm when randomizing");
        for (auto& k : mainKnobs) k->repaint();
    }

    void DelayEditor::showFilterTab (bool filter)
    {
        filterShown = filter;
        tabs.filter = filter;
        visualizer.setVisible (! filter);
        filterView.setVisible (filter);
        tabs.toFront (false);
        tabs.repaint();
    }

    juce::Rectangle<float> DelayEditor::DisplayTabs::tab (int i) const
    {
        // "o ECHOES   FILTER": the dot marks the shown one
        return i == 0 ? juce::Rectangle<float> (0.0f, 0.0f, 98.0f, (float) getHeight())
                      : juce::Rectangle<float> (98.0f, 0.0f, 98.0f, (float) getHeight());
    }

    void DelayEditor::DisplayTabs::paint (juce::Graphics& g)
    {
        const char* names[] = { "ECHOES", "FILTER" };
        g.setFont (theme::caps (12.0f, 0.2f));
        for (int i = 0; i < 2; ++i)
        {
            const auto r = tab (i);
            const bool shown = (i == 1) == filter;
            const float d = 9.0f;
            if (shown)
            {
                g.setColour (theme::mustard);
                g.fillEllipse (r.getX() + 4.0f, r.getCentreY() - d * 0.5f, d, d);
            }
            g.setColour (shown ? theme::textOnDark : hover == i ? theme::textOnDarkDim : theme::textOnDarkFaint);
            g.drawText (names[i], r.withTrimmedLeft (4.0f + d + 7.0f), juce::Justification::centredLeft, false);
        }
    }

    void DelayEditor::DisplayTabs::mouseMove (const juce::MouseEvent& e)
    {
        const int h = tab (0).contains (e.position) ? 0 : tab (1).contains (e.position) ? 1 : -1;
        if (h != hover) { hover = h; repaint(); }
        setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }

    void DelayEditor::DisplayTabs::mouseUp (const juce::MouseEvent& e)
    {
        if (! e.mouseWasClicked()) return;
        if (tab (0).contains (e.position) && onSelect) onSelect (false);
        if (tab (1).contains (e.position) && onSelect) onSelect (true);
    }

    void DelayEditor::resized()
    {
        auto r = getLocalBounds();
        auto title = r.removeFromTop (60).reduced (24, 0);
        if (hasBack) back.setBounds (title.removeFromLeft (28).withSizeKeepingCentre (28, 32));
        // Emblem tile, EKO in the headline face, then the active switch
        emblem.setBounds (title.removeFromLeft (51).withSizeKeepingCentre (51, 34));
        title.removeFromLeft (12);
        titleTextWidth = (int) std::ceil (theme::textWidth (theme::headline (27.0f), "EKO")) + 2;
        titleArea = title.removeFromLeft (titleTextWidth + 12 + 44);
        active.setBounds (titleArea.withTrimmedLeft (titleTextWidth + 12).removeFromLeft (44).withSizeKeepingCentre (44, 22));
        algorithmLock.setBounds (title.removeFromRight (34).withSizeKeepingCentre (34, 34));
        title.removeFromRight (36);
        freezeDividerX = (float) title.getRight() - 18.0f;
        auto freezeArea = title.removeFromRight (120);
        freeze.setBounds (freezeArea.removeFromRight (46).withSizeKeepingCentre (46, 24));
        freezeLabel = freezeArea.withTrimmedRight (10);
        modes.setBounds (juce::Rectangle<int> (0, 0, 3 * 168 + 2 * 18, 34).withCentre ({ getWidth() / 2, title.getCentreY() }));

        r.removeFromTop (6);
        auto body = r.reduced (20, 0);
        const int vizHeight = advancedOpen ? 76 : 186;
        const auto display = body.removeFromTop (vizHeight);
        visualizer.setBounds (display);
        filterView.setBounds (display);
        tabs.setBounds (display.getX() + 12, display.getY() + 9, 200, 24);
        body.removeFromTop (10);
        // The controls sit on a plate in the product colour (as on the website), the
        // band strip and knobs inset on it
        plateArea = body.withTrimmedBottom (6);
        body = body.reduced (14, 0).withTrimmedTop (10);
        band.setBounds (body.removeFromTop (34));

        if (advancedOpen)
        {
            body.removeFromTop (6);
            advancedArea = body.removeFromTop (108);
            auto row = advancedArea.reduced (2, 4).withTrimmedTop (12);   // room for the caption
            auto side = row.removeFromRight (172).reduced (0, 10);
            row.removeFromRight (8);
            const int w = row.getWidth() / (int) advancedKnobs.size();
            for (auto& k : advancedKnobs) k->setBounds (row.removeFromLeft (w));
            // SYNC switch over the M/S selector
            auto syncRow = side.removeFromTop (30);
            sync.setBounds (syncRow.removeFromRight (46).withSizeKeepingCentre (46, 24));
            syncLabel = syncRow;
            side.removeFromTop (10);
            msControl.setBounds (side.removeFromTop (28));
        }
        else
        {
            advancedArea = {};
        }

        body.removeFromTop (advancedOpen ? 4 : 12);
        auto knobs = body.withTrimmedBottom (12);
        const int w = knobs.getWidth() / (int) mainKnobs.size();
        for (auto& k : mainKnobs) k->setBounds (knobs.removeFromLeft (w).reduced (10, 0));
        division.setBounds (getKnob (ids::time).getBounds());
    }

    void DelayEditor::paint (juce::Graphics& g)
    {
        g.fillAll (theme::background);

        // Product plate: mustard-tinted, with the Eko trees printed into its corner
        {
            const auto plate = plateArea.toFloat();
            g.setColour (theme::background.interpolatedWith (theme::mustard, 0.30f));
            g.fillRoundedRectangle (plate, theme::cardRadius);
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (plate, theme::cardRadius);
            g.reduceClipRegion (clip);
            // printed faintly and standing on the plate's bottom edge, the last echo
            // running off the side, so labels stay easy to read
            constexpr float scale = 1.7f;
            g.beginTransparencyLayer (0.30f);
            motifs::ekoTrees (g, juce::AffineTransform::scale (scale).translated (plate.getRight() - scale * 118.0f,
                                                                                  plate.getBottom() - scale * 77.0f),
                              theme::mustard.darker (0.25f), theme::background);
            g.endTransparencyLayer();
        }

        // Title: EKO + active switch, thin dividers like the header
        g.setColour (theme::textPrimary);
        g.setFont (theme::headline (27.0f));
        g.drawText ("EKO", titleArea.withWidth (titleTextWidth).translated (0, 1), juce::Justification::centredLeft, false);
        g.setColour (theme::divider);
        const float y0 = 18.0f, y1 = 42.0f;
        g.fillRect ((float) titleArea.getRight() + 8.0f, y0, 1.0f, y1 - y0);
        g.fillRect ((float) algorithmLock.getX() - 18.0f, y0, 1.0f, y1 - y0);
        g.fillRect (freezeDividerX, y0, 1.0f, y1 - y0);
        g.setColour (theme::textPrimary);
        g.setFont (theme::caps (11.0f, 0.16f));
        g.drawText ("FREEZE", freezeLabel, juce::Justification::centredRight, false);
        g.setColour (theme::divider);
        if (hasBack) g.fillRect ((float) back.getRight() + 8.0f, y0, 1.0f, y1 - y0);

        if (advancedOpen)
        {
            g.setColour (theme::background.interpolatedWith (theme::mustard, 0.6f));
            g.fillRect ((float) advancedArea.getX() + 24.0f, (float) advancedArea.getBottom() + 2.0f,
                        (float) advancedArea.getWidth() - 48.0f, 1.0f);
            g.setColour (theme::textSecondary);
            g.setFont (theme::caps (10.0f, 0.2f));
            g.drawText ("ADVANCED", advancedArea.withHeight (14).translated (24, 0), juce::Justification::centredLeft, false);
            g.setColour (theme::textPrimary);
            g.setFont (theme::caps (11.0f, 0.16f));
            g.drawText ("SYNC", syncLabel, juce::Justification::centredLeft, false);
        }
    }

    // Leaves resting on the display's corner, as on the website
    void DelayEditor::paintOverChildren (juce::Graphics& g)
    {
        const auto v = visualizer.getBounds().toFloat();
        motifs::spray (g, v.getRight() - 18.0f, v.getY() + 8.0f, 32.0f, 0.62f, theme::mustard, theme::terracotta, theme::sage);
    }
}
