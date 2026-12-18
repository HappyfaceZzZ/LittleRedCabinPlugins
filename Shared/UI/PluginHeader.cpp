#include "PluginHeader.h"

namespace lrc::ui
{
    PluginHeader::PluginHeader (Model m) : model (std::move (m))
    {
        for (auto* b : { (juce::Button*) &prevButton, (juce::Button*) &nextButton, (juce::Button*) &undoButton,
                         (juce::Button*) &redoButton, (juce::Button*) &settingsButton, (juce::Button*) &aButton,
                         (juce::Button*) &bButton })
            addAndMakeVisible (b);

        prevButton.onClick = [this] { if (model.previousPreset) model.previousPreset(); refresh(); };
        nextButton.onClick = [this] { if (model.nextPreset) model.nextPreset(); refresh(); };
        undoButton.onClick = [this] { if (model.undo) model.undo(); refresh(); };
        redoButton.onClick = [this] { if (model.redo) model.redo(); refresh(); };
        settingsButton.onClick = [this] { if (model.showSettings) model.showSettings (settingsButton); };
        aButton.onClick = [this] { if (model.selectAB) model.selectAB (0); refresh(); };
        bButton.onClick = [this] { if (model.selectAB) model.selectAB (1); refresh(); };
        aButton.setTooltip ("Compare: settings A");
        bButton.setTooltip ("Compare: settings B");
        aButton.setConnectedEdges (juce::Button::ConnectedOnRight);
        bButton.setConnectedEdges (juce::Button::ConnectedOnLeft);
        RandomizeControl::Model rm;
        rm.profileNames = model.profileNames;
        rm.profileDescriptions = model.profileDescriptions;
        rm.profileIndex = model.profileIndex;
        rm.setProfile = model.setProfile;
        rm.intensity = model.randomIntensity;
        rm.setIntensity = model.setRandomIntensity;
        rm.randomize = [this] { if (model.randomize) model.randomize(); refresh(); };
        randomizer = std::make_unique<RandomizeControl> (std::move (rm));
        addAndMakeVisible (*randomizer);
        prevButton.setColours (theme::textPrimary, theme::textSecondary);
        nextButton.setColours (theme::textPrimary, theme::textSecondary);
        refresh();
        startTimerHz (8);
    }

    PluginHeader::~PluginHeader() { stopTimer(); }

    void PluginHeader::setEmblem (motifs::MotifEmblem::Painter painter, std::function<float()> activity)
    {
        emblem = std::make_unique<motifs::MotifEmblem> (std::move (painter), std::move (activity));
        addAndMakeVisible (*emblem);
        resized();
    }

    void PluginHeader::refresh()
    {
        const auto name = model.presetName ? model.presetName() : juce::String();
        const bool modified = model.presetModified && model.presetModified();
        if (name != shownName || modified != shownModified)
        {
            shownName = name;
            shownModified = modified;
            repaint (presetArea);
        }
        undoButton.setEnabled (model.canUndo && model.canUndo());
        redoButton.setEnabled (model.canRedo && model.canRedo());
        const int ab = model.abSlot ? model.abSlot() : 0;
        aButton.setToggleState (ab == 0, juce::dontSendNotification);
        bButton.setToggleState (ab == 1, juce::dontSendNotification);
        if (randomizer != nullptr)
        {
            randomizer->refresh();
            const int w = randomizer->getPreferredWidth();
            if (w > randomizer->getWidth() && getWidth() > 0) resized();
        }
    }

    void PluginHeader::resized()
    {
        auto r = getLocalBounds().reduced (20, 0);
        dividers.clear();
        const int h = 32;
        auto centreY = [&] (juce::Rectangle<int> a) { return a.withSizeKeepingCentre (a.getWidth(), h); };

        r.removeFromLeft (brandWidth);   // brand
        dividers.push_back (r.getX());
        r.removeFromLeft (14);
        if (emblem != nullptr)
        {
            emblem->setBounds (r.removeFromLeft (emblemWidth).withSizeKeepingCentre (emblemWidth, 36));
            r.removeFromLeft (10);
        }

        settingsButton.setBounds (r.removeFromRight (32).withSizeKeepingCentre (32, 32));
        r.removeFromRight (10);
        dividers.push_back (r.getRight());
        r.removeFromRight (12);
        // Fixed width for the longest character name, so the layout never jumps
        randomizer->setBounds (centreY (r.removeFromRight (juce::jmax (150, randomizer->getPreferredWidth()))));
        r.removeFromRight (12);
        dividers.push_back (r.getRight());
        r.removeFromRight (12);
        bButton.setBounds (centreY (r.removeFromRight (34)));
        aButton.setBounds (centreY (r.removeFromRight (34)).translated (1, 0));
        r.removeFromRight (12);
        dividers.push_back (r.getRight());
        r.removeFromRight (6);
        redoButton.setBounds (r.removeFromRight (32).withSizeKeepingCentre (32, 32));
        undoButton.setBounds (r.removeFromRight (32).withSizeKeepingCentre (32, 32));
        r.removeFromRight (6);
        dividers.push_back (r.getRight());
        r.removeFromRight (8);

        prevButton.setBounds (r.removeFromLeft (28).withSizeKeepingCentre (28, 32));
        nextButton.setBounds (r.removeFromRight (28).withSizeKeepingCentre (28, 32));
        presetArea = r;
    }

    void PluginHeader::paint (juce::Graphics& g)
    {
        g.fillAll (theme::background);
        auto r = getLocalBounds().reduced (20, 0);

        // Brand: the Little Red Cabin logo (leaves around the cabin + three-line type)
        auto brand = r.removeFromLeft (brandWidth).toFloat();
        const float logoH = 46.0f;
        theme::drawBrandLogo (g, { brand.getX(), brand.getCentreY() - logoH * 0.5f, theme::brandLogoWidth (logoH), logoH },
                              theme::textPrimary, juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid);

        // Hairline dividers
        g.setColour (theme::divider);
        for (int x : dividers)
            g.fillRect ((float) x, (float) getHeight() * 0.28f, 1.0f, (float) getHeight() * 0.44f);

        // Preset name (click opens the preset menu); modified presets get an asterisk
        auto name = shownName.toUpperCase();
        if (shownModified) name << " *";
        g.setColour (theme::textPrimary);
        g.setFont (theme::caps (14.0f, 0.22f));
        g.drawFittedText (name, presetArea, juce::Justification::centred, 1, 0.8f);

        // Bottom hairline
        g.setColour (theme::divider);
        g.fillRect (20.0f, (float) getHeight() - 1.0f, (float) getWidth() - 40.0f, 1.0f);
    }

    void PluginHeader::mouseUp (const juce::MouseEvent& e)
    {
        if (presetArea.contains (e.getPosition()) && model.showPresetMenu)
            model.showPresetMenu (*this);   // the owner anchors the menu at getPresetBounds()
    }
}
