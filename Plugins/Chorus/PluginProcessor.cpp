#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Effects/Chorus/ChorusPresets.h"
#include "Shared/Parameters/JuceParameterBridge.h"

using namespace lrc;

namespace
{
    juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;
        params::addToLayout (layout, chorus::registry());
        return layout;
    }

    juce::File defaultPresetDirectory()
    {
        return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                   .getChildFile ("Little Red Cabin").getChildFile ("Chorus").getChildFile ("Presets");
    }

    std::vector<presets::PresetData> factoryPresetData()
    {
        std::vector<presets::PresetData> out;
        for (const auto& f : chorus::factoryPresets())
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

    const juce::Identifier stateTag ("LRCChorusState");
}

juce::AudioProcessor::BusesProperties ChorusAudioProcessor::makeBuses()
{
    return BusesProperties()
        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

ChorusAudioProcessor::ChorusAudioProcessor (juce::File userPresetDirectory)
    : AudioProcessor (makeBuses()),
      apvts (*this, &undoManager, "PARAMETERS", makeLayout()),
      locks (chorus::registry()),
      presets (apvts, chorus::registry(), chorus::ChorusProcessor::descriptor.typeId,
               chorus::ChorusProcessor::descriptor.version,
               userPresetDirectory == juce::File() ? defaultPresetDirectory() : userPresetDirectory)
{
    for (int i = 0; i < chorus::numParameters; ++i)
    {
        raw[(size_t) i] = apvts.getRawParameterValue (chorus::registry()[i].id);
        jassert (raw[(size_t) i] != nullptr);
    }
    presets.setFactoryPresets (factoryPresetData());
    presets.markExternalChange ("Default", true);

    uiContext.getParameter = [this] (const std::string& id) { return apvts.getParameter (id); };
    uiContext.registry = &chorus::registry();
    uiContext.undoManager = &undoManager;
    uiContext.locks = &locks;
}

ChorusAudioProcessor::~ChorusAudioProcessor() = default;

bool ChorusAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return ! (in == juce::AudioChannelSet::stereo() && out == juce::AudioChannelSet::mono());
}

void ChorusAudioProcessor::copyParametersToDsp() noexcept
{
    auto& state = chorusDsp.getParameters();
    for (int i = 0; i < chorus::numParameters; ++i)
        state.set (i, raw[(size_t) i]->load (std::memory_order_relaxed));
}

dsp::TransportInfo ChorusAudioProcessor::transport() const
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

void ChorusAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    copyParametersToDsp();
    chorusDsp.prepare ({ sampleRate, juce::jmax (1, samplesPerBlock), 2 });
    setLatencySamples (chorusDsp.getLatencySamples());
}

void ChorusAudioProcessor::reset()
{
    chorusDsp.reset();
}

void ChorusAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();
    if (n == 0) return;

    // Mono in, stereo out: both sides start as the mono input
    if (numIn == 1 && numOut >= 2) buffer.copyFrom (1, 0, buffer, 0, 0, n);

    copyParametersToDsp();
    chorusDsp.process (buffer.getArrayOfWritePointers(), juce::jmin (2, numOut, buffer.getNumChannels()), n, transport());
}

void ChorusAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // Hosts that bypass without our bypass parameter: keep the DSP running so it
    // can fade out and back in without clicks.
    juce::ScopedNoDenormals noDenormals;
    copyParametersToDsp();
    chorusDsp.getParameters().set (chorus::pBypass, 1.0f);
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    if (numIn == 1 && numOut >= 2) buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
    chorusDsp.process (buffer.getArrayOfWritePointers(), juce::jmin (2, numOut, buffer.getNumChannels()), buffer.getNumSamples(), transport());
    juce::ignoreUnused (midi);
}

juce::AudioProcessorParameter* ChorusAudioProcessor::getBypassParameter() const
{
    return apvts.getParameter (chorus::ids::bypass);
}

float ChorusAudioProcessor::takeInputPeak (int ch)
{
    return const_cast<std::atomic<float>&> (chorusDsp.getVisualState().inPeak[juce::jlimit (0, 1, ch)]).exchange (0.0f);
}

float ChorusAudioProcessor::takeOutputPeak (int ch)
{
    return const_cast<std::atomic<float>&> (chorusDsp.getVisualState().outPeak[juce::jlimit (0, 1, ch)]).exchange (0.0f);
}

void ChorusAudioProcessor::setRandomProfile (int i)
{
    randomProfile = juce::jlimit (0, (int) chorus::randomizationProfiles().size() - 1, i);
}

void ChorusAudioProcessor::randomize (std::uint64_t seed)
{
    const auto& reg = chorus::registry();
    seedCounter = seed != 0 ? seed : seedCounter + 1;

    std::vector<float> current ((size_t) reg.size());
    for (int i = 0; i < reg.size(); ++i)
    {
        auto* p = apvts.getParameter (reg[i].id);
        current[(size_t) i] = p->convertFrom0to1 (p->getValue());
    }

    random::RandomizeOptions o;
    o.intensity = randomIntensity;
    o.seed = seedCounter;
    o.locked = locks.mask();
    o.locked[chorus::pBypass] = true;   // never randomize bypass
    const auto next = random::RandomizationEngine::apply (reg, current, chorus::randomizationProfiles()[(size_t) randomProfile], o);

    undoManager.beginNewTransaction ("Randomize");
    presets::ValueMap values;
    for (int i = 0; i < reg.size(); ++i)
        if (i != chorus::pBypass) values[reg[i].id] = next[(size_t) i];
    presets.applyValues (values);
    presets.markExternalChange();
}

void ChorusAudioProcessor::selectAB (int slot)
{
    undoManager.beginNewTransaction ("A/B");
    ab.select (slot);
}

juce::AudioProcessorEditor* ChorusAudioProcessor::createEditor()
{
    return new ChorusPluginEditor (*this);
}

void ChorusAudioProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::ValueTree root (stateTag);
    root.setProperty ("stateVersion", 1, nullptr);
    root.setProperty ("effect", chorus::ChorusProcessor::descriptor.typeId, nullptr);
    root.setProperty ("effectVersion", chorus::ChorusProcessor::descriptor.version, nullptr);
    root.appendChild (apvts.copyState(), nullptr);
    presets.writeState (root);
    ab.writeState (root);
    root.setProperty ("locks", juce::String (locks.serialise()), nullptr);
    root.setProperty ("randomProfile", juce::String (chorus::randomizationProfiles()[(size_t) randomProfile].id), nullptr);
    root.setProperty ("randomIntensity", randomIntensity, nullptr);
    root.setProperty ("seed", juce::String ((juce::int64) seedCounter), nullptr);
    root.setProperty ("advancedOpen", advancedOpen, nullptr);
    root.setProperty ("editorW", editorSize.x, nullptr);
    root.setProperty ("editorH", editorSize.y, nullptr);
    if (auto xml = root.createXml()) copyXmlToBinary (*xml, dest);
}

void ChorusAudioProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr) return;
    const auto root = juce::ValueTree::fromXml (*xml);
    if (! root.hasType (stateTag)) return;

    const auto params = root.getChildWithName (apvts.state.getType());
    if (params.isValid()) apvts.replaceState (params);

    locks.deserialise (root.getProperty ("locks").toString().toStdString());
    const int p = chorus::findProfile (root.getProperty ("randomProfile").toString().toStdString());
    if (p >= 0) randomProfile = p;
    randomIntensity = juce::jlimit (0.0f, 1.0f, (float) root.getProperty ("randomIntensity", 0.75f));
    seedCounter = (std::uint64_t) root.getProperty ("seed", "0").toString().getLargeIntValue();
    advancedOpen = (bool) root.getProperty ("advancedOpen", false);
    editorSize = { (int) root.getProperty ("editorW", 1000), (int) root.getProperty ("editorH", 600) };
    ab.readState (root);
    presets.readState (root);
    undoManager.clearUndoHistory();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChorusAudioProcessor();
}
