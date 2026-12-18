#pragma once

// Standalone Saturator window: the shared plugin window (header + footer) around the
// Saturator editor body.

#include "PluginProcessor.h"
#include "Shared/Plugin/EffectPluginEditor.h"
#include "Effects/Saturator/SaturatorEditor.h"

class SaturatorPluginEditor : public lrc::plugin::EffectPluginEditor
{
public:
    explicit SaturatorPluginEditor (SaturatorAudioProcessor& p)
        : EffectPluginEditor (p, lrc::ui::theme::terracotta,
                              std::make_unique<lrc::saturator::SaturatorEditor> (p.getUiContext(), p.getDsp().getVisualState()))
    {
        setEmblem ([] (juce::Graphics& g, juce::Rectangle<float> r, float tide, float swell)
                   { lrc::ui::motifs::brasaEmblem (g, r, tide, swell, 3.0f); },
                   p.getDsp().getVisualState());
    }

    lrc::saturator::SaturatorEditor& getSaturatorEditor() { return static_cast<lrc::saturator::SaturatorEditor&> (getBody()); }
};
