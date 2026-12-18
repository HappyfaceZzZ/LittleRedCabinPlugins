#pragma once

// Standalone plugin wrapper shared by every Little Red Cabin effect (VST3 / Standalone).
//
// A thin layer around a framework-independent dsp::EffectModule: it exposes the
// effect's registry as host parameters (APVTS), copies parameter values into the
// module every block, and adds the standalone-only services (presets, A/B, undo,
// randomize, plugin state). FLORA will host the same modules directly.
//
// An effect plugin derives from this, passes its EffectInfo and its module, and
// implements createEditor().

#include <juce_audio_processors/juce_audio_processors.h>
#include "../Audio/EffectModule.h"
#include "../Audio/EffectFrame.h"
#include "../Presets/FactoryPreset.h"
#include "../Presets/PresetManager.h"
#include "../Randomization/ParameterLocks.h"
#include "../Randomization/RandomizationProfile.h"
#include "../UI/EffectUiContext.h"

namespace lrc::plugin
{
    // Everything the wrapper needs to know about an effect. All references point to
    // static data that outlives every plugin instance.
    struct EffectInfo
    {
        const params::ParameterRegistry& registry;
        const dsp::EffectDescriptor& descriptor;
        const std::vector<presets::FactoryPreset>& factoryPresets;
        const std::vector<random::RandomizationProfile>& profiles;
        const char* productName;     // host-visible name (matches PRODUCT_NAME in CMake)
        const char* folderName;      // "<user app data>/Little Red Cabin/<folderName>/Presets"
        const char* stateTag;        // root tag of the plugin state (never changes once released)
        const char* bypassId = "bypass";
        const char* outputId = "output";
        // Parameters Randomize never touches, besides bypass (performance switches).
        std::vector<std::string> neverRandomized = {};
        // Parameters presets and A/B leave alone, besides bypass, band solo and auto gain.
        std::vector<std::string> notInPresets = {};
    };

    class EffectAudioProcessor : public juce::AudioProcessor
    {
    public:
        // userPresetDirectory: empty = <user app data>/Little Red Cabin/<folderName>/Presets
        EffectAudioProcessor (const EffectInfo& info, std::unique_ptr<dsp::EffectModule> module,
                              juce::File userPresetDirectory = {});
        ~EffectAudioProcessor() override;

        void prepareToPlay (double sampleRate, int samplesPerBlock) override;
        void releaseResources() override {}
        bool isBusesLayoutSupported (const BusesLayout&) const override;
        void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
        void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
        using AudioProcessor::processBlock;
        void reset() override;

        bool hasEditor() const override { return true; }

        const juce::String getName() const override { return info.productName; }
        bool acceptsMidi() const override { return false; }
        bool producesMidi() const override { return false; }
        bool isMidiEffect() const override { return false; }
        double getTailLengthSeconds() const override { return module->getTailSeconds(); }
        juce::AudioProcessorParameter* getBypassParameter() const override;

        int getNumPrograms() override { return 1; }
        int getCurrentProgram() override { return 0; }
        void setCurrentProgram (int) override {}
        const juce::String getProgramName (int) override { return {}; }
        void changeProgramName (int, const juce::String&) override {}

        void getStateInformation (juce::MemoryBlock&) override;
        void setStateInformation (const void*, int) override;

        // --- Services used by the editor (message thread) ---------------------------------
        const EffectInfo& getInfo() const noexcept { return info; }
        juce::UndoManager& getUndoManager() { return undoManager; }
        juce::AudioProcessorValueTreeState& getState() { return apvts; }
        const ui::EffectUiContext& getUiContext() const { return uiContext; }
        dsp::EffectModule& getModule() { return *module; }
        presets::PresetManager& getPresets() { return presets; }
        presets::ABComparison& getAB() { return ab; }
        random::ParameterLocks& getLocks() { return locks; }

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
        // Moving decoration in the window (effects that have any); a user setting
        bool isAnimationOn() const noexcept { return animationOn; }
        void setAnimationOn (bool b) { animationOn = b; }
        juce::Point<int> getEditorSize() const noexcept { return editorSize; }
        void setEditorSize (juce::Point<int> s) { editorSize = s; }

        // Meter peaks since the last call (UI thread), linear
        float takeInputPeak (int ch);
        float takeOutputPeak (int ch);
        // Current auto gain correction (dB)
        float getAutoGainDb() const;

    private:
        static BusesProperties makeBuses();

        const EffectInfo& info;
        std::unique_ptr<dsp::EffectModule> module;
        juce::UndoManager undoManager;
        juce::AudioProcessorValueTreeState apvts;
        std::vector<std::atomic<float>*> raw;
        random::ParameterLocks locks;
        presets::PresetManager presets;
        presets::ABComparison ab { presets };
        ui::EffectUiContext uiContext;
        int bypassIndex = -1;

        int randomProfile = 0;
        float randomIntensity = 0.75f;
        std::uint64_t seedCounter = 0;
        bool advancedOpen = false, animationOn = true;
        juce::Point<int> editorSize { 1200, 600 };

        void copyParametersToDsp() noexcept;
        void processModule (juce::AudioBuffer<float>&);
        dsp::TransportInfo transport() const;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectAudioProcessor)
    };
}
