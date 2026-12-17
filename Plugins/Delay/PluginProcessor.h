#pragma once

// Standalone Delay plugin (VST3 / Standalone), product name "Eko" (code names stay "Delay").
//
// Everything a standalone effect needs (host parameters, presets, A/B, undo,
// randomize, plugin state) lives in the shared lrc::plugin::EffectAudioProcessor;
// this class only names the effect and creates its module and editor. FLORA will
// host the same DelayProcessor directly.

#include "Shared/Plugin/EffectAudioProcessor.h"
#include "Effects/Delay/DelayProcessor.h"
#include "Effects/Delay/DelayRandomizer.h"

class DelayAudioProcessor : public lrc::plugin::EffectAudioProcessor
{
public:
    // userPresetDirectory: empty = <user app data>/Little Red Cabin/Eko/Presets
    explicit DelayAudioProcessor (juce::File userPresetDirectory = {});

    static const lrc::plugin::EffectInfo& info();

    juce::AudioProcessorEditor* createEditor() override;
    lrc::delay::DelayProcessor& getDsp() { return static_cast<lrc::delay::DelayProcessor&> (getModule()); }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DelayAudioProcessor)
};
