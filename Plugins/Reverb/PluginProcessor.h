#pragma once

// Standalone Reverb plugin (VST3 / Standalone), product name "Norrsken" (code names stay
// "Reverb").
//
// Everything a standalone effect needs (host parameters, presets, A/B, undo,
// randomize, plugin state) lives in the shared lrc::plugin::EffectAudioProcessor;
// this class only names the effect and creates its module and editor. FLORA will
// host the same ReverbProcessor directly.

#include "Shared/Plugin/EffectAudioProcessor.h"
#include "Effects/Reverb/ReverbProcessor.h"
#include "Effects/Reverb/ReverbRandomizer.h"

class ReverbAudioProcessor : public lrc::plugin::EffectAudioProcessor
{
public:
    // userPresetDirectory: empty = <user app data>/Little Red Cabin/Norrsken/Presets
    explicit ReverbAudioProcessor (juce::File userPresetDirectory = {});

    static const lrc::plugin::EffectInfo& info();

    juce::AudioProcessorEditor* createEditor() override;
    lrc::reverb::ReverbProcessor& getDsp() { return static_cast<lrc::reverb::ReverbProcessor&> (getModule()); }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReverbAudioProcessor)
};
