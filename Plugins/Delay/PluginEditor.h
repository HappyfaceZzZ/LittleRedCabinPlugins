#pragma once

// Standalone Delay window: the shared plugin window (header + footer) around the
// Delay editor body.

#include "PluginProcessor.h"
#include "Shared/Plugin/EffectPluginEditor.h"
#include "Effects/Delay/DelayEditor.h"

class DelayPluginEditor : public lrc::plugin::EffectPluginEditor
{
public:
    explicit DelayPluginEditor (DelayAudioProcessor& p)
        : EffectPluginEditor (p, lrc::ui::theme::mustard,
                              std::make_unique<lrc::delay::DelayEditor> (p.getUiContext(), p.getDsp().getVisualState()))
    {
        setEmblem ([] (juce::Graphics& g, juce::Rectangle<float> r, float tide, float swell)
                   { lrc::ui::motifs::ekoEmblem (g, r, tide, swell, 3.0f); },
                   p.getDsp().getVisualState());
    }

    lrc::delay::DelayEditor& getDelayEditor() { return static_cast<lrc::delay::DelayEditor&> (getBody()); }
};
