#pragma once

// Standalone Chorus plugin (VST3 / Standalone), product name "Krusning".
//
// Everything a standalone effect needs (host parameters, presets, A/B, undo,
// randomize, plugin state) lives in the shared lrc::plugin::EffectAudioProcessor;
// this class only names the effect and creates its module and editor. FLORA will
// host the same ChorusProcessor directly.

#include "Shared/Plugin/EffectAudioProcessor.h"
#include "Effects/Chorus/ChorusProcessor.h"
#include "Effects/Chorus/ChorusRandomizer.h"

class ChorusAudioProcessor : public lrc::plugin::EffectAudioProcessor
{
public:
    // userPresetDirectory: empty = <user app data>/Little Red Cabin/Krusning/Presets
    explicit ChorusAudioProcessor (juce::File userPresetDirectory = {});

    static const lrc::plugin::EffectInfo& info();

    juce::AudioProcessorEditor* createEditor() override;
    lrc::chorus::ChorusProcessor& getDsp() { return static_cast<lrc::chorus::ChorusProcessor&> (getModule()); }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChorusAudioProcessor)
};
