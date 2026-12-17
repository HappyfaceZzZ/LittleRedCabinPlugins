#include "ChorusCompactEditor.h"

namespace lrc::chorus
{
    using namespace lrc::ui;

    ChorusCompactEditor::ChorusCompactEditor (const EffectUiContext& c, const VisualState& visuals)
        : ctx (c),
          visualizer (visuals, true),
          active (c, ids::bypass, theme::sage, true),
          depth (c, ids::depth, theme::sage),
          mix (c, ids::mix, theme::sage),
          emblem ([] (juce::Graphics& g, juce::Rectangle<float> r, float tide, float swell)
                   { motifs::krusningEmblem (g, r, tide, swell, 3.0f); },
                   [&visuals, last = std::uint32_t (0), idle = 0] () mutable
                   {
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
        addAndMakeVisible (depth);
        addAndMakeVisible (mix);
        addAndMakeVisible (lock);
        addAndMakeVisible (expand);
        active.setTooltip ("Effect on / off");
        depth.setLabelFontSize (12.0f);
        mix.setLabelFontSize (10.5f);
        lock.onClick = [this]
        {
            if (ctx.locks != nullptr) ctx.locks->setModuleLocked (! ctx.locks->isModuleLocked());
            timerCallback();
        };
        expand.onClick = [this] { if (onExpand) onExpand(); };
        setTitle ("Krusning module");
        timerCallback();
        startTimerHz (10);
        setSize (logicalWidth, logicalHeight);
    }

    ChorusCompactEditor::~ChorusCompactEditor() { stopTimer(); }

    void ChorusCompactEditor::timerCallback()
    {
        const auto& d = ctx.def (ids::algorithm);
        auto name = juce::String (d.format (ctx.value (ids::algorithm))).toUpperCase();
        if ((int) ctx.value (ids::algorithm) == (int) Algorithm::dimension)
        {
            // The unit's buttons in, e.g. "DIM 1+3"
            juce::StringArray in;
            for (int k = 0; k < 4; ++k)
                if (ctx.value (ids::dimButtons[k]) >= 0.5f) in.add (juce::String (k + 1));
            if (! in.isEmpty()) name = "DIM " + in.joinIntoString ("+");
        }
        if (name != shownAlgorithm) { shownAlgorithm = name; repaint (algoArea); }
        const bool locked = ctx.locks != nullptr && ctx.locks->isModuleLocked();
        lock.setIcon (locked ? icons::Icon::lockClosed : icons::Icon::lockOpen);
        lock.setTooltip (locked ? "Module locked: randomize leaves it alone" : "Lock this module when randomizing");
    }

    void ChorusCompactEditor::cycleAlgorithm()
    {
        auto& p = ctx.param (ids::algorithm);
        const int next = ((int) ctx.value (ids::algorithm) + 1) % numAlgorithms;
        p.beginChangeGesture();
        p.setValueNotifyingHost (p.convertTo0to1 ((float) next));
        p.endChangeGesture();
        timerCallback();
    }

    void ChorusCompactEditor::resized()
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
        depth.setBounds (r.removeFromTop (138).reduced (34, 0));
        auto bottom = r.removeFromTop (70).reduced (12, 0);
        mix.setBounds (bottom.removeFromLeft (72));
        lock.setBounds (bottom.removeFromRight (34).withSizeKeepingCentre (30, 30));
        algoArea = bottom.reduced (4, 14);
        expand.setBounds (r.withSizeKeepingCentre (36, juce::jmin (26, r.getHeight())));
    }

    void ChorusCompactEditor::paint (juce::Graphics& g)
    {
        const auto card = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (theme::background);
        g.fillRoundedRectangle (card, theme::cardRadius);
        g.setColour (theme::espresso);
        g.drawRoundedRectangle (card, theme::cardRadius, 1.0f);

        // Sage plate behind the controls, as in the expanded editor
        g.setColour (theme::background.interpolatedWith (theme::sage, 0.30f));
        g.fillRoundedRectangle (plateArea.toFloat(), theme::radius + 1.0f);

        icons::draw (g, icons::Icon::grip, handleArea.toFloat().withSizeKeepingCentre (16.0f, 16.0f), theme::textPrimary);
        g.setColour (theme::textPrimary);
        g.setFont (theme::headline (19.0f));
        g.drawText ("KRUSNING", titleArea.translated (0, 1), juce::Justification::centredLeft, false);

        // Algorithm indicator: a small outlined key; click to cycle
        g.setColour (theme::textPrimary.withAlpha (0.55f));
        g.drawRoundedRectangle (algoArea.toFloat(), theme::radius, 1.0f);
        g.setColour (theme::textPrimary);
        g.setFont (theme::caps (10.5f, 0.18f));
        g.drawText (shownAlgorithm, algoArea, juce::Justification::centred, false);
    }

    void ChorusCompactEditor::mouseUp (const juce::MouseEvent& e)
    {
        if (e.mouseWasClicked() && algoArea.contains (e.getPosition())) cycleAlgorithm();
    }

    void ChorusCompactEditor::mouseDrag (const juce::MouseEvent& e)
    {
        if (handleArea.contains (e.getMouseDownPosition()) && onHandleDrag) onHandleDrag (e);
    }
}
