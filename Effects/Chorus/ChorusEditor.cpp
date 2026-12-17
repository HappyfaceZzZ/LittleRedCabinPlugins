#include "ChorusEditor.h"

namespace lrc::chorus
{
    using namespace lrc::ui;

    ChorusEditor::ChorusEditor (const EffectUiContext& c, const VisualState& visuals)
        : ctx (c),
          visualizer (visuals, false),
          active (c, ids::bypass, theme::sage, true),
          modes (c, ids::algorithm),
          sync (c, ids::sync, theme::sage),
          band (c, theme::sage)
    {
        addAndMakeVisible (band);
        addAndMakeVisible (visualizer);
        addAndMakeVisible (active);
        addAndMakeVisible (modes);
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
        for (auto& k : advancedKnobs)
        {
            const int index = registry().indexOf (k->getParameterId());
            bool enabled = isRelevant (index, algo);
            if (k->getParameterId() == ids::division) enabled = synced;
            if (k->isEnabled() != enabled) k->setEnabled (enabled);
        }
        getKnob (ids::rate).repaint();
        const bool locked = ctx.locks != nullptr && ctx.locks->isLocked (ids::algorithm);
        algorithmLock.setIcon (locked ? icons::Icon::lockClosed : icons::Icon::lockOpen);
        algorithmLock.setToggleState (locked, juce::dontSendNotification);
        algorithmLock.setTooltip (locked ? "Algorithm locked: Randomize keeps it" : "Lock the algorithm when randomizing");
        for (auto& k : mainKnobs) k->repaint();
    }

    void ChorusEditor::resized()
    {
        auto r = getLocalBounds();
        auto title = r.removeFromTop (60).reduced (24, 0);
        if (hasBack) back.setBounds (title.removeFromLeft (28).withSizeKeepingCentre (28, 32));
        titleArea = title.removeFromLeft (230);
        active.setBounds (titleArea.withTrimmedLeft (144).removeFromLeft (46).withSizeKeepingCentre (46, 24));
        algorithmLock.setBounds (title.removeFromRight (34).withSizeKeepingCentre (34, 34));
        modes.setBounds (juce::Rectangle<int> (0, 0, 3 * 168 + 2 * 18, 34).withCentre ({ getWidth() / 2, title.getCentreY() }));

        r.removeFromTop (6);
        auto body = r.reduced (20, 0);
        const int vizHeight = advancedOpen ? 76 : 186;
        visualizer.setBounds (body.removeFromTop (vizHeight));
        body.removeFromTop (8);
        band.setBounds (body.removeFromTop (34));

        if (advancedOpen)
        {
            body.removeFromTop (6);
            advancedArea = body.removeFromTop (108);
            auto row = advancedArea.reduced (24, 4).withTrimmedTop (12);   // room for the caption
            const int syncW = 110;
            auto syncArea = row.removeFromRight (syncW);
            const int w = row.getWidth() / (int) advancedKnobs.size();
            for (auto& k : advancedKnobs) k->setBounds (row.removeFromLeft (w).reduced (8, 0));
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

        // Title: CHORUS + active switch, thin dividers like the header
        g.setColour (theme::textPrimary);
        g.setFont (theme::caps (24.0f, 0.24f));
        g.drawText ("CHORUS", titleArea.withWidth (140), juce::Justification::centredLeft, false);
        g.setColour (theme::divider);
        const float y0 = 18.0f, y1 = 42.0f;
        g.fillRect ((float) titleArea.getRight() + 8.0f, y0, 1.0f, y1 - y0);
        g.fillRect ((float) algorithmLock.getX() - 18.0f, y0, 1.0f, y1 - y0);
        if (hasBack) g.fillRect ((float) back.getRight() + 8.0f, y0, 1.0f, y1 - y0);

        if (advancedOpen)
        {
            g.setColour (theme::hairline);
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
}
