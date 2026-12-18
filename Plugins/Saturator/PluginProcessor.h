#pragma once

// Standalone Saturator plugin (VST3 / Standalone), product name "Brasa" (code names stay
// "Saturator").
//
// Everything a standalone effect needs (host parameters, presets, A/B, undo,
// randomize, plugin state) lives in the shared lrc::plugin::EffectAudioProcessor;
// this class only names the effect and creates its module and editor. FLORA will
// host the same SaturatorProcessor directly.

#include "Shared/Plugin/EffectAudioProcessor.h"
#include "Effects/Saturator/SaturatorProcessor.h"
#include "Effects/Saturator/SaturatorRandomizer.h"

class SaturatorAudioProcessor : public lrc::plugin::EffectAudioProcessor
{
public:
    // userPresetDirectory: empty = <user app data>/Little Red Cabin/Brasa/Presets
    explicit SaturatorAudioProcessor (juce::File userPresetDirectory = {});

    static const lrc::plugin::EffectInfo& info();

    juce::AudioProcessorEditor* createEditor() override;
    lrc::saturator::SaturatorProcessor& getDsp() { return static_cast<lrc::saturator::SaturatorProcessor&> (getModule()); }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SaturatorAudioProcessor)
};
