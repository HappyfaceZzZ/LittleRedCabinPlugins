#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Effects/Reverb/ReverbPresets.h"

using namespace lrc;

const plugin::EffectInfo& ReverbAudioProcessor::info()
{
    // The state tag and preset folder identify saved projects and user presets:
    // never change them once released.
    // Freeze is a performance switch: Randomize, presets and A/B leave it alone
    // (a preset never loads frozen).
    static const plugin::EffectInfo i {
        reverb::registry(), reverb::ReverbProcessor::descriptor, reverb::factoryPresets(),
        reverb::randomizationProfiles(), "Norrsken", "Norrsken", "LRCReverbState",
        reverb::ids::bypass, reverb::ids::output,
        { reverb::ids::freeze },
        { reverb::ids::freeze } };
    return i;
}

ReverbAudioProcessor::ReverbAudioProcessor (juce::File userPresetDirectory)
    : EffectAudioProcessor (info(), std::make_unique<reverb::ReverbProcessor>(), userPresetDirectory)
{
}

juce::AudioProcessorEditor* ReverbAudioProcessor::createEditor()
{
    return new ReverbPluginEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ReverbAudioProcessor();
}
