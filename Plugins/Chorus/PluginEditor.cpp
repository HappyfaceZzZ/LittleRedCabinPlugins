#include "PluginEditor.h"

using namespace lrc;

namespace { int openEditors = 0; }   // message thread only

ChorusPluginEditor::ChorusPluginEditor (ChorusAudioProcessor& p)
    : AudioProcessorEditor (p), processor (p)
{
    ++openEditors;
    setLookAndFeel (&lookAndFeel.get());
    juce::LookAndFeel::setDefaultLookAndFeel (&lookAndFeel.get());   // popups and dialogs
    setWantsKeyboardFocus (true);

    ui::PluginHeader::Model hm;
    hm.presetName      = [this] { return processor.getPresets().getCurrentName(); };
    hm.presetModified  = [this] { return processor.getPresets().isModified(); };
    hm.previousPreset  = [this] { processor.getPresets().loadPrevious(); };
    hm.nextPreset      = [this] { processor.getPresets().loadNext(); };
    hm.showPresetMenu  = [this] (juce::Component&) { showPresetMenu(); };
    hm.undo            = [this] { processor.getUndoManager().undo(); };
    hm.redo            = [this] { processor.getUndoManager().redo(); };
    hm.canUndo         = [this] { return processor.getUndoManager().canUndo(); };
    hm.canRedo         = [this] { return processor.getUndoManager().canRedo(); };
    hm.abSlot          = [this] { return processor.getAB().getActive(); };
    hm.selectAB        = [this] (int s) { processor.selectAB (s); };
    hm.profileNames    = []
    {
        juce::StringArray names;
        for (auto& pr : chorus::randomizationProfiles()) names.add (pr.name);
        return names;
    };
    hm.profileIndex    = [this] { return processor.getRandomProfile(); };
    hm.setProfile      = [this] (int i) { processor.setRandomProfile (i); };
    hm.randomize       = [this] { processor.randomize(); };
    hm.showSettings    = [this] (juce::Component& a) { showSettingsMenu (a); };
    header = std::make_unique<ui::PluginHeader> (std::move (hm));

    body = std::make_unique<chorus::ChorusEditor> (processor.getUiContext(), processor.getDsp().getVisualState());
    body->setAdvancedOpen (processor.isAdvancedOpen());

    ui::PluginFooter::Model fm;
    fm.takeInputPeak  = [this] (int c) { return processor.takeInputPeak (c); };
    fm.takeOutputPeak = [this] (int c) { return processor.takeOutputPeak (c); };
    fm.advancedOpen   = [this] { return processor.isAdvancedOpen(); };
    fm.setAdvancedOpen = [this] (bool b) { processor.setAdvancedOpen (b); body->setAdvancedOpen (b); };
    fm.autoGainDb     = [this] { return processor.getDsp().getVisualState().autoGainDb.load (std::memory_order_relaxed); };
    footer = std::make_unique<ui::PluginFooter> (processor.getUiContext(), chorus::ids::output, chorus::ids::autoGain,
                                                 ui::theme::sage, std::move (fm));

    content.addAndMakeVisible (*header);
    content.addAndMakeVisible (*body);
    content.addAndMakeVisible (*footer);
    addAndMakeVisible (content);
    content.setBounds (0, 0, logicalWidth, logicalHeight);
    header->setBounds (0, 0, logicalWidth, 64);
    body->setBounds (0, 64, logicalWidth, chorus::ChorusEditor::logicalHeight);
    footer->setBounds (0, 64 + chorus::ChorusEditor::logicalHeight, logicalWidth, logicalHeight - 64 - chorus::ChorusEditor::logicalHeight);

    // Restore the saved size before limits are applied, then keep the aspect ratio.
    const auto saved = processor.getEditorSize();
    setResizable (true, true);
    setResizeLimits (700, 420, 2000, 1200);
    getConstrainer()->setFixedAspectRatio ((double) logicalWidth / (double) logicalHeight);
    setSize (juce::jlimit (700, 2000, saved.x), juce::jlimit (420, 1200, saved.x * logicalHeight / logicalWidth));
    sizeRestored = true;
}

ChorusPluginEditor::~ChorusPluginEditor()
{
    setLookAndFeel (nullptr);
    if (--openEditors == 0) juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

void ChorusPluginEditor::resized()
{
    const float scale = (float) getWidth() / (float) logicalWidth;
    content.setTransform (juce::AffineTransform::scale (scale));
    if (sizeRestored) processor.setEditorSize ({ getWidth(), getHeight() });
}

bool ChorusPluginEditor::keyPressed (const juce::KeyPress& k)
{
    const auto mods = k.getModifiers();
    if (mods.isCommandDown() && k.getKeyCode() == 'Z')
    {
        if (mods.isShiftDown()) processor.getUndoManager().redo(); else processor.getUndoManager().undo();
        header->refresh();
        return true;
    }
    if (mods.isCommandDown() && k.getKeyCode() == 'Y') { processor.getUndoManager().redo(); header->refresh(); return true; }
    return false;
}

void ChorusPluginEditor::showPresetMenu()
{
    auto& pm = processor.getPresets();
    juce::PopupMenu menu;
    std::map<juce::String, juce::PopupMenu> byCategory;
    juce::PopupMenu user;
    for (int i = 0; i < pm.getNumPresets(); ++i)
    {
        const auto& p = pm.getPreset (i);
        if (p.isFactory) byCategory[p.category].addItem (i + 1, p.name, true, i == pm.getCurrentIndex());
        else user.addItem (i + 1, p.name, true, i == pm.getCurrentIndex());
    }
    menu.addSectionHeader ("Factory presets");
    for (auto& [cat, sub] : byCategory) menu.addSubMenu (cat, sub);
    menu.addSectionHeader ("User presets");
    if (user.getNumItems() > 0) for (juce::PopupMenu::MenuItemIterator it (user); it.next();) menu.addItem (it.getItem());
    else menu.addItem (-100, "(none saved yet)", false);
    menu.addSeparator();
    menu.addItem (-1, "Save preset as...");

    const auto area = header->localAreaToGlobal (header->getPresetBounds());
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (area).withMinimumWidth (area.getWidth()),
                        [sp = juce::Component::SafePointer<ChorusPluginEditor> (this)] (int r)
                        {
                            if (sp == nullptr || r == 0) return;
                            if (r == -1) { sp->savePresetAs(); return; }
                            if (r > 0) sp->processor.getPresets().loadPreset (r - 1);
                            sp->header->refresh();
                        });
}

void ChorusPluginEditor::savePresetAs()
{
    saveDialog = std::make_unique<juce::AlertWindow> ("Save preset", "Name of the new user preset:", juce::MessageBoxIconType::NoIcon, this);
    saveDialog->addTextEditor ("name", processor.getPresets().getCurrentName());
    saveDialog->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    saveDialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    saveDialog->enterModalState (true, juce::ModalCallbackFunction::create ([sp = juce::Component::SafePointer<ChorusPluginEditor> (this)] (int r)
    {
        if (sp == nullptr) return;
        if (r == 1)
        {
            juce::String error;
            const auto name = sp->saveDialog->getTextEditorContents ("name");
            if (! sp->processor.getPresets().saveUserPreset (name, &error))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Preset not saved", error);
        }
        sp->saveDialog.reset();
        sp->header->refresh();
    }), false);
}

void ChorusPluginEditor::showSettingsMenu (juce::Component& anchor)
{
    auto& pm = processor.getPresets();
    juce::PopupMenu menu;
    menu.addSectionHeader ("Presets");
    menu.addItem (1, "Save preset as...");
    const int cur = pm.getCurrentIndex();
    const bool userPreset = cur >= 0 && ! pm.getPreset (cur).isFactory;
    menu.addItem (2, "Delete \"" + pm.getCurrentName() + "\"", userPreset);
    menu.addItem (3, "Show preset folder");
    menu.addSectionHeader ("Compare");
    menu.addItem (4, processor.getAB().getActive() == 0 ? "Copy A to B" : "Copy B to A");
    menu.addSectionHeader ("Randomize");
    juce::PopupMenu intensity;
    for (int pct : { 25, 50, 75, 100 })
        intensity.addItem (100 + pct, juce::String (pct) + "%", true, std::abs (processor.getRandomIntensity() * 100.0f - (float) pct) < 1.0f);
    menu.addSubMenu ("Intensity", intensity);
    menu.addItem (5, "Last seed: " + juce::String ((juce::int64) processor.getLastSeed()), false);
    menu.addSeparator();
    menu.addItem (6, "Reset window size");
    menu.addItem (7, "Little Red Cabin Chorus " + juce::String (JucePlugin_VersionString), false);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&anchor),
                        [sp = juce::Component::SafePointer<ChorusPluginEditor> (this)] (int r)
                        {
                            if (sp == nullptr) return;
                            auto& proc = sp->processor;
                            if (r == 1) sp->savePresetAs();
                            if (r == 2) proc.getPresets().deleteUserPreset (proc.getPresets().getCurrentIndex());
                            if (r == 3)
                            {
                                proc.getPresets().getUserDirectory().createDirectory();
                                proc.getPresets().getUserDirectory().startAsProcess();
                            }
                            if (r == 4) proc.getAB().copyActiveToOther();
                            if (r == 6) sp->setSize (logicalWidth, logicalHeight);
                            if (r > 100) proc.setRandomIntensity ((float) (r - 100) / 100.0f);
                            sp->header->refresh();
                        });
}
