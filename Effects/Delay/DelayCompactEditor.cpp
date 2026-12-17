#include "DelayCompactEditor.h"

namespace lrc::delay
{
    using namespace lrc::ui;

    DelayCompactEditor::DelayCompactEditor (const EffectUiContext& c, const VisualState& visuals)
        : ctx (c),
          visualizer (visuals, true),
          active (c, ids::bypass, theme::mustard, true),
          time (c, ids::time, theme::mustard),
          division (c, ids::division, theme::mustard),
          mix (c, ids::mix, theme::mustard),
          emblem ([] (juce::Graphics& g, juce::Rectangle<float> r, float tide, float swell)
                   { motifs::ekoEmblem (g, r, tide, swell, 3.0f); },
                   [&visuals, last = std::uint32_t (0), idle = 0] () mutable
                   {
                       // breathes with the wet signal while audio runs
                       const auto counter = visuals.blockCounter.load (std::memory_order_relaxed);
                       idle = counter != last ? 0 : idle + 1;
                       last = counter;
                       if (idle > 10 || visuals.bypassed.load (std::memory_order_relaxed)) return 0.0f;
                       return 0.35f + 0.65f * visuals.mix.load (std::memory_order_relaxed);
                   })
    {
        addAndMakeVisible (emblem);
        addAndMakeVisible (visualizer);
        addAndMakeVisible (active);
        addAndMakeVisible (time);
        addChildComponent (division);
        addAndMakeVisible (mix);
        addAndMakeVisible (lock);
        addAndMakeVisible (expand);
        active.setTooltip ("Effect on / off");
        time.setLabelFontSize (12.0f);
        division.setLabelFontSize (12.0f);
        division.setLabel ("TIME");
        mix.setLabelFontSize (10.5f);
        lock.onClick = [this]
        {
            if (ctx.locks != nullptr) ctx.locks->setModuleLocked (! ctx.locks->isModuleLocked());
            timerCallback();
        };
        expand.onClick = [this] { if (onExpand) onExpand(); };
        setTitle ("Eko module");
        timerCallback();
        startTimerHz (10);
        setSize (logicalWidth, logicalHeight);
    }

    DelayCompactEditor::~DelayCompactEditor() { stopTimer(); }

    void DelayCompactEditor::timerCallback()
    {
        const auto& d = ctx.def (ids::algorithm);
        const auto name = juce::String (d.format (ctx.value (ids::algorithm))).toUpperCase();
        if (name != shownAlgorithm) { shownAlgorithm = name; repaint (algoArea); }
        const bool synced = ctx.value (ids::sync) >= 0.5f;
        if (time.isVisible() == synced) { time.setVisible (! synced); division.setVisible (synced); }
        const bool locked = ctx.locks != nullptr && ctx.locks->isModuleLocked();
        lock.setIcon (locked ? icons::Icon::lockClosed : icons::Icon::lockOpen);
        lock.setTooltip (locked ? "Module locked: randomize leaves it alone" : "Lock this module when randomizing");
    }

    void DelayCompactEditor::cycleAlgorithm()
    {
        auto& p = ctx.param (ids::algorithm);
        const int next = ((int) ctx.value (ids::algorithm) + 1) % numAlgorithms;
        p.beginChangeGesture();
        p.setValueNotifyingHost (p.convertTo0to1 ((float) next));
        p.endChangeGesture();
        timerCallback();
    }

    void DelayCompactEditor::resized()
    {
        auto r = getLocalBounds().reduced (1);
        auto header = r.removeFromTop (44).reduced (12, 0);
        handleArea = header.removeFromLeft (18);
        header.removeFromLeft (8);
        active.setBounds (header.removeFromRight (40).withSizeKeepingCentre (40, 20));
        emblem.setBounds (header.removeFromLeft (36).withSizeKeepingCentre (36, 24));
        header.removeFromLeft (9);
        titleArea = header;

        visualizer.setBounds (r.removeFromTop (82).reduced (6, 0));
        r.removeFromTop (10);
        plateArea = r.withTrimmedBottom (17).reduced (6, 0);
        time.setBounds (r.removeFromTop (138).reduced (34, 0));
        division.setBounds (time.getBounds());
        auto bottom = r.removeFromTop (70).reduced (12, 0);
        mix.setBounds (bottom.removeFromLeft (72));
        lock.setBounds (bottom.removeFromRight (34).withSizeKeepingCentre (30, 30));
        algoArea = bottom.reduced (4, 14);
        expand.setBounds (r.withSizeKeepingCentre (36, juce::jmin (26, r.getHeight())));
    }

    void DelayCompactEditor::paint (juce::Graphics& g)
    {
        const auto card = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (theme::background);
        g.fillRoundedRectangle (card, theme::cardRadius);
        g.setColour (theme::espresso);
        g.drawRoundedRectangle (card, theme::cardRadius, 1.0f);

        // Mustard plate behind the controls, as in the expanded editor
        g.setColour (theme::background.interpolatedWith (theme::mustard, 0.30f));
        g.fillRoundedRectangle (plateArea.toFloat(), theme::radius + 1.0f);

        icons::draw (g, icons::Icon::grip, handleArea.toFloat().withSizeKeepingCentre (16.0f, 16.0f), theme::textPrimary);
        g.setColour (theme::textPrimary);
        g.setFont (theme::headline (19.0f));
        g.drawText ("EKO", titleArea.translated (0, 1), juce::Justification::centredLeft, false);

        // Algorithm indicator: a small outlined key; click to cycle
        g.setColour (theme::textPrimary.withAlpha (0.55f));
        g.drawRoundedRectangle (algoArea.toFloat(), theme::radius, 1.0f);
        g.setColour (theme::textPrimary);
        g.setFont (theme::caps (10.5f, 0.18f));
        g.drawText (shownAlgorithm, algoArea, juce::Justification::centred, false);
    }

    void DelayCompactEditor::mouseUp (const juce::MouseEvent& e)
    {
        if (e.mouseWasClicked() && algoArea.contains (e.getPosition())) cycleAlgorithm();
    }

    void DelayCompactEditor::mouseDrag (const juce::MouseEvent& e)
    {
        if (handleArea.contains (e.getMouseDownPosition()) && onHandleDrag) onHandleDrag (e);
    }
}
