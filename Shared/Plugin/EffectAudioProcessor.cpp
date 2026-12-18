#include "EffectAudioProcessor.h"
#include "../Parameters/JuceParameterBridge.h"
#include "../Randomization/RandomizationEngine.h"

namespace lrc::plugin
{
    namespace
    {
        juce::AudioProcessorValueTreeState::ParameterLayout makeLayout (const params::ParameterRegistry& registry)
        {
            juce::AudioProcessorValueTreeState::ParameterLayout layout;
            params::addToLayout (layout, registry);
            return layout;
        }

        juce::File defaultPresetDirectory (const char* folderName)
        {
            return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                       .getChildFile ("Little Red Cabin").getChildFile (folderName).getChildFile ("Presets");
        }

        std::vector<presets::PresetData> factoryPresetData (const std::vector<presets::FactoryPreset>& table)
        {
            std::vector<presets::PresetData> out;
            for (const auto& f : table)
            {
                presets::PresetData p;
                p.name = f.name;
                p.category = f.category;
                p.description = f.purpose;
                for (auto& [id, v] : f.values) p.values[id] = v;
                out.push_back (std::move (p));
            }
            return out;
        }

        float takePeak (const dsp::FrameVisualState* v, bool input, int ch)
        {
            if (v == nullptr) return 0.0f;
            auto& a = const_cast<std::atomic<float>&> (input ? v->inPeak[juce::jlimit (0, 1, ch)]
                                                             : v->outPeak[juce::jlimit (0, 1, ch)]);
            return a.exchange (0.0f);
        }
    }

    juce::AudioProcessor::BusesProperties EffectAudioProcessor::makeBuses()
    {
        return BusesProperties()
            .withInput ("Input", juce::AudioChannelSet::stereo(), true)
            .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
    }

    static std::vector<std::string> idsNotInPresets (const EffectInfo& i)
    {
        std::vector<std::string> ids { i.bypassId, params::common::ids::bandSolo, params::common::ids::autoGain,
                                       params::common::ids::delta };
        ids.insert (ids.end(), i.notInPresets.begin(), i.notInPresets.end());
        return ids;
    }

    EffectAudioProcessor::EffectAudioProcessor (const EffectInfo& i, std::unique_ptr<dsp::EffectModule> m,
                                                juce::File userPresetDirectory)
        : AudioProcessor (makeBuses()),
          info (i),
          module (std::move (m)),
          apvts (*this, &undoManager, "PARAMETERS", makeLayout (i.registry)),
          locks (i.registry),
          presets (apvts, i.registry, i.descriptor.typeId, i.descriptor.version,
                   userPresetDirectory == juce::File() ? defaultPresetDirectory (i.folderName) : userPresetDirectory,
                   idsNotInPresets (i))
    {
        jassert (module != nullptr);
        // Hosts may ask before prepareToPlay (the VST3 wrapper reports it on creation)
        setLatencySamples (module->getLatencySamples());
        for (int k = 0; k < info.registry.size(); ++k)
        {
            raw.push_back (apvts.getRawParameterValue (info.registry[k].id));
            jassert (raw.back() != nullptr);
        }
        bypassIndex = info.registry.indexOf (info.bypassId);
        presets.setFactoryPresets (factoryPresetData (info.factoryPresets));
        presets.markExternalChange ("Default", true);

        uiContext.getParameter = [this] (const std::string& id) { return apvts.getParameter (id); };
        uiContext.registry = &info.registry;
        uiContext.undoManager = &undoManager;
        uiContext.locks = &locks;
    }

    EffectAudioProcessor::~EffectAudioProcessor() = default;

    bool EffectAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
    {
        const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
        if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
        if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
        return ! (in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::mono());
    }

    void EffectAudioProcessor::copyParametersToDsp() noexcept
    {
        auto& state = module->getParameters();
        for (int k = 0; k < (int) raw.size(); ++k)
            state.set (k, raw[(size_t) k]->load (std::memory_order_relaxed));
    }

    dsp::TransportInfo EffectAudioProcessor::transport() const
    {
        dsp::TransportInfo t;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                if (auto bpm = pos->getBpm()) t.bpm = *bpm;
                t.isPlaying = pos->getIsPlaying();
            }
        return t;
    }

    void EffectAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
    {
        copyParametersToDsp();
        module->prepare ({ sampleRate, juce::jmax (1, samplesPerBlock), 2 });
        setLatencySamples (module->getLatencySamples());
    }

    void EffectAudioProcessor::reset()
    {
        module->reset();
    }

    void EffectAudioProcessor::processModule (juce::AudioBuffer<float>& buffer)
    {
        const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
        const int n = buffer.getNumSamples();
        if (n == 0) return;
        // Mono in, stereo out: both sides start as the mono input
        if (numIn == 1 && numOut >= 2) buffer.copyFrom (1, 0, buffer, 0, 0, n);
        module->process (buffer.getArrayOfWritePointers(), juce::jmin (2, numOut, buffer.getNumChannels()), n, transport());
    }

    void EffectAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
    {
        juce::ScopedNoDenormals noDenormals;
        copyParametersToDsp();
        processModule (buffer);
    }

    void EffectAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
    {
        // Hosts that bypass without our bypass parameter: keep the DSP running so it
        // can fade out and back in without clicks.
        juce::ScopedNoDenormals noDenormals;
        copyParametersToDsp();
        if (bypassIndex >= 0) module->getParameters().set (bypassIndex, 1.0f);
        processModule (buffer);
    }

    juce::AudioProcessorParameter* EffectAudioProcessor::getBypassParameter() const
    {
        return apvts.getParameter (info.bypassId);
    }

    float EffectAudioProcessor::takeInputPeak (int ch)  { return takePeak (module->getFrameVisualState(), true, ch); }
    float EffectAudioProcessor::takeOutputPeak (int ch) { return takePeak (module->getFrameVisualState(), false, ch); }

    float EffectAudioProcessor::getAutoGainDb() const
    {
        const auto* v = module->getFrameVisualState();
        return v != nullptr ? v->autoGainDb.load (std::memory_order_relaxed) : 0.0f;
    }

    void EffectAudioProcessor::setRandomProfile (int i)
    {
        randomProfile = juce::jlimit (0, (int) info.profiles.size() - 1, i);
    }

    void EffectAudioProcessor::randomize (std::uint64_t seed)
    {
        const auto& reg = info.registry;
        seedCounter = seed != 0 ? seed : seedCounter + 1;

        std::vector<float> current ((size_t) reg.size());
        for (int k = 0; k < reg.size(); ++k)
        {
            auto* p = apvts.getParameter (reg[k].id);
            current[(size_t) k] = p->convertFrom0to1 (p->getValue());
        }

        random::RandomizeOptions o;
        o.intensity = randomIntensity;
        o.seed = seedCounter;
        o.locked = locks.mask();
        std::vector<int> excluded;
        if (bypassIndex >= 0) excluded.push_back (bypassIndex);   // never randomize bypass
        // Listening aids are never randomized
        for (const char* id : { params::common::ids::delta, params::common::ids::bandSolo })
            if (const int k = reg.indexOf (id); k >= 0) excluded.push_back (k);
        for (auto& id : info.neverRandomized)
            if (const int k = reg.indexOf (id); k >= 0) excluded.push_back (k);
        for (int k : excluded) o.locked[(size_t) k] = true;
        const auto next = random::RandomizationEngine::apply (reg, current, info.profiles[(size_t) randomProfile], o);

        undoManager.beginNewTransaction ("Randomize");
        // Every value goes in (applyValues would reset a missing one to its default); the
        // excluded ones are passed on unchanged.
        presets::ValueMap values;
        for (int k = 0; k < reg.size(); ++k)
            values[reg[k].id] = std::find (excluded.begin(), excluded.end(), k) == excluded.end() ? next[(size_t) k] : current[(size_t) k];
        presets.applyValues (values);
        presets.markExternalChange();
    }

    void EffectAudioProcessor::selectAB (int slot)
    {
        undoManager.beginNewTransaction ("A/B");
        ab.select (slot);
    }

    void EffectAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
    {
        juce::ValueTree root (info.stateTag);
        root.setProperty ("stateVersion", 1, nullptr);
        root.setProperty ("effect", info.descriptor.typeId, nullptr);
        root.setProperty ("effectVersion", info.descriptor.version, nullptr);
        root.appendChild (apvts.copyState(), nullptr);
        presets.writeState (root);
        ab.writeState (root);
        root.setProperty ("locks", juce::String (locks.serialise()), nullptr);
        root.setProperty ("randomProfile", juce::String (info.profiles[(size_t) randomProfile].id), nullptr);
        root.setProperty ("randomIntensity", randomIntensity, nullptr);
        root.setProperty ("seed", juce::String ((juce::int64) seedCounter), nullptr);
        root.setProperty ("advancedOpen", advancedOpen, nullptr);
        root.setProperty ("animation", animationOn, nullptr);
        root.setProperty ("editorW", editorSize.x, nullptr);
        root.setProperty ("editorH", editorSize.y, nullptr);
        if (auto xml = root.createXml()) copyXmlToBinary (*xml, dest);
    }

    void EffectAudioProcessor::setStateInformation (const void* data, int size)
    {
        const auto xml = getXmlFromBinary (data, size);
        if (xml == nullptr) return;
        const auto root = juce::ValueTree::fromXml (*xml);
        if (! root.hasType (info.stateTag)) return;

        const auto params = root.getChildWithName (apvts.state.getType());
        if (params.isValid()) apvts.replaceState (params);

        locks.deserialise (root.getProperty ("locks").toString().toStdString());
        const auto profileId = root.getProperty ("randomProfile").toString().toStdString();
        for (size_t k = 0; k < info.profiles.size(); ++k)
            if (info.profiles[k].id == profileId) randomProfile = (int) k;
        randomIntensity = juce::jlimit (0.0f, 1.0f, (float) root.getProperty ("randomIntensity", 0.75f));
        seedCounter = (std::uint64_t) root.getProperty ("seed", "0").toString().getLargeIntValue();
        advancedOpen = (bool) root.getProperty ("advancedOpen", false);
        animationOn = (bool) root.getProperty ("animation", true);
        editorSize = { (int) root.getProperty ("editorW", 1200), (int) root.getProperty ("editorH", 600) };
        ab.readState (root);
        presets.readState (root);
        undoManager.clearUndoHistory();
    }
}
