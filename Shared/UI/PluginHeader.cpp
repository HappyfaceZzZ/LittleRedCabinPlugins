#include "PluginHeader.h"
#include "Logotype.h"

namespace lrc::ui
{
    PluginHeader::PluginHeader (Model m) : model (std::move (m))
    {
        for (auto* b : { (juce::Button*) &prevButton, (juce::Button*) &nextButton, (juce::Button*) &undoButton,
                         (juce::Button*) &redoButton, (juce::Button*) &settingsButton, (juce::Button*) &aButton,
                         (juce::Button*) &bButton, (juce::Button*) &profileButton, (juce::Button*) &randomButton })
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
        profileButton.setConnectedEdges (juce::Button::ConnectedOnRight);
        profileButton.setDropdownArrow (true);
        randomButton.setConnectedEdges (juce::Button::ConnectedOnLeft);
        profileButton.setTooltip ("Sound character used by Randomize");
        randomButton.setTooltip ("Randomize within the selected sound character (locked controls stay)");
        randomButton.setFill (theme::mustard);
        randomButton.setIcon (icons::Icon::dice);
        profileButton.onClick = [this]
        {
            if (! model.profileNames) return;
            juce::PopupMenu menu;
            menu.addSectionHeader ("Randomize character");
            const auto names = model.profileNames();
            const int current = model.profileIndex ? model.profileIndex() : -1;
            for (int i = 0; i < names.size(); ++i) menu.addItem (i + 1, names[i], true, i == current);
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&profileButton),
                                [sp = juce::Component::SafePointer<PluginHeader> (this)] (int r)
                                {
                                    if (sp != nullptr && r > 0 && sp->model.setProfile) { sp->model.setProfile (r - 1); sp->refresh(); }
                                });
        };
        randomButton.onClick = [this] { if (model.randomize) model.randomize(); refresh(); };
        prevButton.setColours (theme::textPrimary, theme::textSecondary);
        nextButton.setColours (theme::textPrimary, theme::textSecondary);
        refresh();
        startTimerHz (8);
    }

    PluginHeader::~PluginHeader() { stopTimer(); }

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
        if (model.profileNames && model.profileIndex)
        {
            const auto names = model.profileNames();
            const int i = model.profileIndex();
            const auto text = juce::isPositiveAndBelow (i, names.size()) ? names[i] : juce::String ("Profile");
            if (profileButton.getButtonText() != text) profileButton.setButtonText (text);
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

        settingsButton.setBounds (r.removeFromRight (32).withSizeKeepingCentre (32, 32));
        r.removeFromRight (10);
        dividers.push_back (r.getRight());
        r.removeFromRight (12);
        randomButton.setBounds (centreY (r.removeFromRight (124)));
        profileButton.setBounds (centreY (r.removeFromRight (108)).translated (1, 0));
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

        // Brand: hand-drawn cabin icon + geometric three-line logotype
        auto brand = r.removeFromLeft (brandWidth).toFloat();
        const float iconH = 46.0f, typeH = iconH * 0.78f;
        const auto icon = juce::Rectangle<float> (brand.getX(), brand.getCentreY() - iconH * 0.5f, iconH * 0.98f, iconH);
        theme::drawBrandIcon (g, icon, theme::textPrimary);
        logotype::draw (g, { icon.getRight() + iconH * 0.16f, brand.getCentreY() - typeH * 0.5f }, typeH,
                        logotype::Style {}, theme::textPrimary);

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
