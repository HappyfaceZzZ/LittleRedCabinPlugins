#pragma once

// Standalone Chorus window: shared header + Chorus editor body + shared footer.
// Laid out at a logical 1000 x 600 and scaled as a whole (vector drawing, so it
// stays sharp at any size and display scale).

#include "PluginProcessor.h"
#include "Effects/Chorus/ChorusEditor.h"
#include "Shared/UI/PluginHeader.h"
#include "Shared/UI/PluginFooter.h"

class ChorusPluginEditor : public juce::AudioProcessorEditor
{
public:
    static constexpr int logicalWidth = 1000, logicalHeight = 600;

    explicit ChorusPluginEditor (ChorusAudioProcessor&);
    ~ChorusPluginEditor() override;

    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    lrc::chorus::ChorusEditor& getChorusEditor() { return *body; }
    lrc::ui::PluginFooter& getFooter() { return *footer; }
    lrc::ui::PluginHeader& getHeader() { return *header; }

private:
    void showPresetMenu();
    void showSettingsMenu (juce::Component& anchor);
    void savePresetAs();

    ChorusAudioProcessor& processor;
    // Shared by all open editors; it is also the default for popups and dialogs.
    juce::SharedResourcePointer<lrc::ui::theme::LookAndFeel> lookAndFeel;
    juce::Component content;
    std::unique_ptr<lrc::ui::PluginHeader> header;
    std::unique_ptr<lrc::chorus::ChorusEditor> body;
    std::unique_ptr<lrc::ui::PluginFooter> footer;
    juce::TooltipWindow tooltips { this, 700 };
    std::unique_ptr<juce::AlertWindow> saveDialog;
    bool sizeRestored = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChorusPluginEditor)
};
