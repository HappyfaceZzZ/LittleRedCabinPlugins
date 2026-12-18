#pragma once

// Standalone Chorus window: the shared plugin window (header + footer) around the
// Chorus editor body.

#include "PluginProcessor.h"
#include "Shared/Plugin/EffectPluginEditor.h"
#include "Effects/Chorus/ChorusEditor.h"

class ChorusPluginEditor : public lrc::plugin::EffectPluginEditor
{
public:
    explicit ChorusPluginEditor (ChorusAudioProcessor& p)
        : EffectPluginEditor (p, lrc::ui::theme::sage,
                              std::make_unique<lrc::chorus::ChorusEditor> (p.getUiContext(), p.getDsp().getVisualState()))
    {
        setEmblem ([] (juce::Graphics& g, juce::Rectangle<float> r, float tide, float swell)
                   { lrc::ui::motifs::krusningEmblem (g, r, tide, swell, 3.0f); },
                   p.getDsp().getVisualState());
    }

    lrc::chorus::ChorusEditor& getChorusEditor() { return static_cast<lrc::chorus::ChorusEditor&> (getBody()); }
};
