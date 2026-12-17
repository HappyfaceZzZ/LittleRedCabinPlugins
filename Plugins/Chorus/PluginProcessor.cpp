#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Effects/Chorus/ChorusPresets.h"
#include "Effects/Chorus/ChorusRandomizer.h"

using namespace lrc;

const plugin::EffectInfo& ChorusAudioProcessor::info()
{
    // The state tag and preset folder identify saved projects and user presets:
    // never change them once released.
    static const plugin::EffectInfo i {
        chorus::registry(), chorus::ChorusProcessor::descriptor, chorus::factoryPresets(),
        chorus::randomizationProfiles(), "Krusning", "Krusning", "LRCChorusState" };
    return i;
}

ChorusAudioProcessor::ChorusAudioProcessor (juce::File userPresetDirectory)
    : EffectAudioProcessor (info(), std::make_unique<chorus::ChorusProcessor>(), userPresetDirectory)
{
}

juce::AudioProcessorEditor* ChorusAudioProcessor::createEditor()
{
    return new ChorusPluginEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChorusAudioProcessor();
}
