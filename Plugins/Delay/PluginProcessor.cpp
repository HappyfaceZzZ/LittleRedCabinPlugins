#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Effects/Delay/DelayPresets.h"

using namespace lrc;

const plugin::EffectInfo& DelayAudioProcessor::info()
{
    // The state tag and preset folder identify saved projects and user presets:
    // never change them once released.
    // Sync, Division and Freeze are performance switches: Randomize leaves them alone,
    // and presets / A/B leave Freeze alone (a preset never loads frozen).
    static const plugin::EffectInfo i {
        delay::registry(), delay::DelayProcessor::descriptor, delay::factoryPresets(),
        delay::randomizationProfiles(), "Eko", "Eko", "LRCDelayState",
        delay::ids::bypass, delay::ids::output,
        { delay::ids::freeze, delay::ids::sync, delay::ids::division },
        { delay::ids::freeze } };
    return i;
}

DelayAudioProcessor::DelayAudioProcessor (juce::File userPresetDirectory)
    : EffectAudioProcessor (info(), std::make_unique<delay::DelayProcessor>(), userPresetDirectory)
{
}

juce::AudioProcessorEditor* DelayAudioProcessor::createEditor()
{
    return new DelayPluginEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DelayAudioProcessor();
}
