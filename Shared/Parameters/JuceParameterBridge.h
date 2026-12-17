#pragma once

// Builds JUCE host parameters from a framework-independent ParameterRegistry.
//
// `idPrefix` is empty for a standalone plugin ("rate"). A FLORA host would pass the
// module instance's stable id ("chorus-7f3a.") so every instance gets its own
// parameters without depending on the position in the chain.

#include <juce_audio_processors/juce_audio_processors.h>
#include "ParameterRegistry.h"

namespace lrc::params
{
    inline juce::NormalisableRange<float> makeRange (const ParameterDefinition& d)
    {
        if (d.isChoice() || d.isToggle())
            return { d.minValue, d.maxValue, 1.0f };

        const ParameterDefinition copy = d;   // captured by value: lambdas outlive the call
        return juce::NormalisableRange<float> (
            d.minValue, d.maxValue,
            [copy] (float, float, float n) { return copy.fromNormalised (n); },
            [copy] (float, float, float v) { return copy.toNormalised (v); },
            [copy] (float, float, float v) { return copy.clamp (v); });
    }

    inline std::unique_ptr<juce::RangedAudioParameter> makeParameter (const ParameterDefinition& d, const juce::String& idPrefix = {})
    {
        const juce::ParameterID pid (idPrefix + juce::String (d.id), d.versionHint);
        const juce::String name (d.name);

        if (d.isToggle())
            return std::make_unique<juce::AudioParameterBool> (pid, name, d.defaultValue >= 0.5f,
                juce::AudioParameterBoolAttributes().withAutomatable (d.automatable));

        if (d.isChoice())
        {
            juce::StringArray items;
            for (auto& c : d.choices) items.add (juce::String (c));
            return std::make_unique<juce::AudioParameterChoice> (pid, name, items, (int) d.defaultValue,
                juce::AudioParameterChoiceAttributes().withAutomatable (d.automatable));
        }

        const ParameterDefinition copy = d;
        auto attributes = juce::AudioParameterFloatAttributes()
            .withAutomatable (d.automatable)
            .withStringFromValueFunction ([copy] (float v, int) { return juce::String (copy.format (v)); })
            .withValueFromStringFunction ([copy] (const juce::String& t)
            {
                float v = copy.defaultValue;
                copy.parse (t.toStdString(), v);
                return v;
            });
        return std::make_unique<juce::AudioParameterFloat> (pid, name, makeRange (d), d.defaultValue, attributes);
    }

    inline void addToLayout (juce::AudioProcessorValueTreeState::ParameterLayout& layout,
                             const ParameterRegistry& registry, const juce::String& idPrefix = {})
    {
        for (const auto& d : registry.all())
            layout.add (makeParameter (d, idPrefix));
    }
}
