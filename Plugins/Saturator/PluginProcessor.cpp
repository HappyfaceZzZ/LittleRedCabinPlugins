#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Effects/Saturator/SaturatorPresets.h"

using namespace lrc;

const plugin::EffectInfo& SaturatorAudioProcessor::info()
{
    // The state tag and preset folder identify saved projects and user presets:
    // never change them once released.
    static const plugin::EffectInfo i {
        saturator::registry(), saturator::SaturatorProcessor::descriptor, saturator::factoryPresets(),
        saturator::randomizationProfiles(), "Brasa", "Brasa", "LRCSaturatorState",
        saturator::ids::bypass, saturator::ids::output };
    return i;
}

SaturatorAudioProcessor::SaturatorAudioProcessor (juce::File userPresetDirectory)
    : EffectAudioProcessor (info(), std::make_unique<saturator::SaturatorProcessor>(), userPresetDirectory)
{
}

juce::AudioProcessorEditor* SaturatorAudioProcessor::createEditor()
{
    return new SaturatorPluginEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SaturatorAudioProcessor();
}
