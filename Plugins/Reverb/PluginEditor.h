#pragma once

// Standalone Reverb window: the shared plugin window (header + footer) around the
// Reverb editor body, under Norrsken's sky: the Aurora knob turns the whole window from
// day to a night with northern lights (see ReverbSky).

#include "PluginProcessor.h"
#include "Shared/Plugin/EffectPluginEditor.h"
#include "Effects/Reverb/ReverbEditor.h"
#include "Effects/Reverb/ReverbSky.h"

class ReverbPluginEditor : public lrc::plugin::EffectPluginEditor, private juce::Timer
{
public:
    explicit ReverbPluginEditor (ReverbAudioProcessor& p)
        : EffectPluginEditor (p, lrc::ui::theme::sage,
                              std::make_unique<lrc::reverb::ReverbEditor> (p.getUiContext(), p.getDsp().getVisualState())),
          processor (p)
    {
        setEmblem ([] (juce::Graphics& g, juce::Rectangle<float> r, float tide, float swell)
                   { lrc::ui::motifs::norrskenEmblem (g, r, tide, swell, 3.0f); },
                   p.getDsp().getVisualState());

        setHasAnimation (true);
        setBackdrop ([this] (juce::Graphics& g, juce::Rectangle<float> area)
        {
            // Every paint pass of this window starts here: its own palette, then its sky
            lrc::ui::theme::applyPalette (sky.palette());
            sky.paint (g, area);
        });
        updateSky (0.0);
        startTimerHz (20);   // the curtains move slowly: 20 frames a second is smooth
    }

    ~ReverbPluginEditor() override
    {
        stopTimer();
        lrc::ui::theme::applyPalette (lrc::ui::theme::dayPalette());
    }

    lrc::reverb::ReverbEditor& getReverbEditor() { return static_cast<lrc::reverb::ReverbEditor&> (getBody()); }
    lrc::reverb::ReverbSky& getSky() { return sky; }

    // Reads the Aurora knob and the sound and moves the sky on by `dt` seconds; `settle`
    // jumps to where it is heading (tests, screenshots). Repaints what changed.
    void updateSky (double dt, bool settle = false)
    {
        const auto& v = processor.getDsp().getVisualState();
        const float aurora = processor.getState().getRawParameterValue ("glow")->load() * 0.01f;
        const float tail = v.tailLevel.load (std::memory_order_relaxed);
        const bool bypassed = v.bypassed.load (std::memory_order_relaxed);
        const float activity = bypassed ? 0.0f : juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (tail, -100.0f) + 48.0f) / 36.0f);
        const bool frozen = v.freeze.load (std::memory_order_relaxed) > 0.5f;
        const bool motion = processor.isAnimationOn();

        sky.setAurora (aurora);
        sky.advance (dt, activity, frozen, motion);
        if (settle) sky.settle();

        // A new palette reaches every part of the window; moving curtains only need the
        // window repainted (the parts paint over the sky)
        const bool paletteMoved = sky.getAurora() != lastAurora || sky.getNight() != lastNight;
        lastAurora = sky.getAurora();
        lastNight = sky.getNight();
        if (paletteMoved) repaintEverything();
        else if (motion && sky.curtainStrength() > 0.003f) repaint();
    }

private:
    void timerCallback() override
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const double dt = lastTime > 0.0 ? (now - lastTime) * 0.001 : 0.0;
        lastTime = now;
        if (isShowing()) updateSky (dt);
    }

    ReverbAudioProcessor& processor;
    lrc::reverb::ReverbSky sky;
    float lastAurora = -1.0f, lastNight = -1.0f;
    double lastTime = 0.0;
};
