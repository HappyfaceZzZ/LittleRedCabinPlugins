#pragma once

// Standalone Chorus plugin wrapper (VST3 / Standalone).
//
// A thin layer around the framework-independent ChorusProcessor: it exposes the
// registry as host parameters (APVTS), copies parameter values into the module
// every block, and adds the standalone-only services (presets, A/B, undo,
// randomize, plugin state). FLORA will host the same ChorusProcessor directly.

#include <juce_audio_processors/juce_audio_processors.h>
#include "Effects/Chorus/ChorusProcessor.h"
#include "Effects/Chorus/ChorusRandomizer.h"
#include "Shared/Presets/PresetManager.h"
#include "Shared/Randomization/ParameterLocks.h"
#include "Shared/UI/EffectUiContext.h"

class ChorusAudioProcessor : public juce::AudioProcessor
{
public:
    // userPresetDirectory: empty = <user app data>/Little Red Cabin/Chorus/Presets
    explicit ChorusAudioProcessor (juce::File userPresetDirectory = {});
    ~ChorusAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    void reset() override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Chorus"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return chorusDsp.getTailSeconds(); }
    juce::AudioProcessorParameter* getBypassParameter() const override;

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- Services used by the editor (message thread) ---------------------------------
    juce::UndoManager& getUndoManager() { return undoManager; }
    juce::AudioProcessorValueTreeState& getState() { return apvts; }
    const lrc::ui::EffectUiContext& getUiContext() const { return uiContext; }
    lrc::chorus::ChorusProcessor& getDsp() { return chorusDsp; }
    lrc::presets::PresetManager& getPresets() { return presets; }
    lrc::presets::ABComparison& getAB() { return ab; }
    lrc::random::ParameterLocks& getLocks() { return locks; }

    int getRandomProfile() const noexcept { return randomProfile; }
    void setRandomProfile (int i);
    float getRandomIntensity() const noexcept { return randomIntensity; }
    void setRandomIntensity (float v) { randomIntensity = juce::jlimit (0.0f, 1.0f, v); }
    std::uint64_t getLastSeed() const noexcept { return seedCounter; }
    // Randomizes with the next seed (or `seed` if given): one undoable step.
    void randomize (std::uint64_t seed = 0);
    void selectAB (int slot);

    bool isAdvancedOpen() const noexcept { return advancedOpen; }
    void setAdvancedOpen (bool b) { advancedOpen = b; }
    juce::Point<int> getEditorSize() const noexcept { return editorSize; }
    void setEditorSize (juce::Point<int> s) { editorSize = s; }

    // Meter peaks since the last call (UI thread), linear
    float takeInputPeak (int ch);
    float takeOutputPeak (int ch);

private:
    static BusesProperties makeBuses();

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;
    lrc::chorus::ChorusProcessor chorusDsp;
    std::array<std::atomic<float>*, lrc::chorus::numParameters> raw {};
    lrc::random::ParameterLocks locks;
    lrc::presets::PresetManager presets;
    lrc::presets::ABComparison ab { presets };
    lrc::ui::EffectUiContext uiContext;

    int randomProfile = 0;
    float randomIntensity = 0.75f;
    std::uint64_t seedCounter = 0;
    bool advancedOpen = false;
    juce::Point<int> editorSize { 1000, 600 };

    void copyParametersToDsp() noexcept;
    lrc::dsp::TransportInfo transport() const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChorusAudioProcessor)
};
