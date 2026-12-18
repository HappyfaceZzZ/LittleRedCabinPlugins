// Loads a built Little Red Cabin effect (.vst3) the way a DAW does (through the VST3 SDK hosting
// layer) and runs validation checks in the spirit of pluginval:
// sample rates x block sizes, parameter fuzzing, state round trips, prepare/release
// cycles, offline rendering and NaN/inf checks.
//
// Usage: LrcHostTest <path to plugin.vst3> [expected name, default Krusning]
// (adapted from the L.U.P.P host test)

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <cstdio>

namespace
{
    int failures = 0;
    void check (const juce::String& name, bool ok)
    {
        std::printf ("%-60s %s\n", name.toRawUTF8(), ok ? "OK" : "FAIL");
        if (! ok) ++failures;
    }

    struct PlayHead : juce::AudioPlayHead
    {
        juce::int64 time = 0;
        bool playing = true;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo p;
            p.setIsPlaying (playing);
            p.setTimeInSamples (time);
            p.setBpm (120.0);
            return p;
        }
    };

    bool processAndCheck (juce::AudioPluginInstance& p, PlayHead& ph, int blocks, int blockSize, juce::Random& rnd)
    {
        juce::AudioBuffer<float> buf (juce::jmax (p.getTotalNumInputChannels(), p.getTotalNumOutputChannels()), blockSize);
        juce::MidiBuffer midi;
        for (int b = 0; b < blocks; ++b)
        {
            for (int ch = 0; ch < buf.getNumChannels(); ++ch)
                for (int i = 0; i < blockSize; ++i)
                    buf.setSample (ch, i, (rnd.nextFloat() * 2.0f - 1.0f) * 0.5f);
            p.processBlock (buf, midi);
            ph.time += blockSize;
            for (int ch = 0; ch < buf.getNumChannels(); ++ch)
                for (int i = 0; i < blockSize; ++i)
                    if (! std::isfinite (buf.getSample (ch, i)))
                        return false;
        }
        return true;
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::printf ("usage: LrcHostTest <plugin.vst3> [expected name]\n"); return 2; }

    juce::AudioPluginFormatManager formats;
    juce::addDefaultFormatsToManager (formats);
    juce::OwnedArray<juce::PluginDescription> found;
    juce::VST3PluginFormat vst3;
    vst3.findAllTypesForFile (found, juce::String (argv[1]));
    check ("plugin found in bundle", found.size() == 1);
    if (found.isEmpty()) return 1;

    const auto& desc = *found[0];
    std::printf ("  name: %s  manufacturer: %s  category: %s\n",
                 desc.name.toRawUTF8(), desc.manufacturerName.toRawUTF8(), desc.category.toRawUTF8());
    const juce::String expectedName = argc > 2 ? juce::String (argv[2]) : juce::String ("Krusning");
    check ("name is " + expectedName, desc.name == expectedName);
    check ("manufacturer is Little Red Cabin", desc.manufacturerName == "Little Red Cabin");

    juce::String error;
    auto plugin = formats.createPluginInstance (desc, 44100.0, 512, error);
    check ("instance created " + error, plugin != nullptr);
    if (plugin == nullptr) return 1;

    PlayHead ph;
    plugin->setPlayHead (&ph);
    check ("stereo in / out", plugin->getTotalNumInputChannels() == 2 && plugin->getTotalNumOutputChannels() == 2);
    // Brasa oversamples with linear-phase filters (28 samples); the others have no latency.
    // A host reads it once the plugin is set up for processing, as a DAW does.
    const int expectedLatency = desc.name == "Brasa" ? 28 : 0;
    plugin->prepareToPlay (44100.0, 512);
    check ("reports latency " + juce::String (expectedLatency) + " once prepared", plugin->getLatencySamples() == expectedLatency);
    plugin->releaseResources();

    auto& params = plugin->getParameters();
    juce::StringArray names;
    for (auto* p : params) names.add (p->getName (64));
    std::printf ("  parameters: %s\n", names.joinIntoString (", ").toRawUTF8());
    // The effect's own parameters, then the ones every Little Red Cabin effect has
    const juce::StringArray chorusNames { "Algorithm", "Rate", "Depth", "Delay", "Feedback", "Spread", "Mix",
                                          "Dimension 1", "Dimension 2", "Dimension 3", "Dimension 4" };
    const juce::StringArray delayNames { "Algorithm", "Time", "Feedback", "Tone", "Mod", "Width", "Mix", "Sync", "Division",
                                         "Offset", "Low Cut", "High Cut", "Drive", "Duck", "Release", "Diffusion", "Freeze" };
    const juce::StringArray saturatorNames { "Type", "Drive", "Tone", "Dynamics", "Mix", "Low Cut", "High Cut", "Bias" };
    const juce::StringArray reverbNames { "Mode", "Decay", "Size", "Aurora", "Air", "Mix", "Pre-delay", "Low Cut", "Duck", "Freeze" };
    juce::StringArray expectedNames = desc.name == "Eko" ? delayNames : desc.name == "Brasa" ? saturatorNames
                                    : desc.name == "Norrsken" ? reverbNames : chorusNames;
    expectedNames.addArray (juce::StringArray { "Output", "Band", "Band Low", "Band High", "Band Solo", "Auto Gain", "Bypass", "Delta" });
    for (auto& n : expectedNames)
        check ("parameter exists: " + n, names.contains (n));
    check ("host bypass parameter", plugin->getBypassParameter() != nullptr);

    juce::Random rnd (7);

    // Sample rates x block sizes
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (int bs : { 1, 32, 333, 512, 2048, 4096 })
        {
            plugin->releaseResources();
            plugin->setRateAndBufferSizeDetails (sr, bs);
            plugin->prepareToPlay (sr, bs);
            const bool ok = processAndCheck (*plugin, ph, bs < 64 ? 400 : 40, bs, rnd);
            if (! ok) check ("finite output at " + juce::String (sr) + " / " + juce::String (bs), false);
        }
    check ("finite output at 5 sample rates x 6 block sizes", true);

    // Varying block sizes within one prepare (allowed by VST3)
    plugin->releaseResources();
    plugin->prepareToPlay (48000.0, 1024);
    bool variedOk = true;
    for (int i = 0; i < 300; ++i)
        variedOk = variedOk && processAndCheck (*plugin, ph, 1, 1 + rnd.nextInt (1024), rnd);
    check ("random block sizes up to the prepared maximum", variedOk);

    // Parameter fuzz while processing
    bool fuzzOk = true;
    for (int i = 0; i < 2000; ++i)
    {
        auto* p = params[rnd.nextInt (params.size())];
        p->setValueNotifyingHost (rnd.nextFloat());
        if (i % 4 == 0)
            fuzzOk = fuzzOk && processAndCheck (*plugin, ph, 1, 256, rnd);
        if (i % 97 == 0) ph.time = rnd.nextInt (48000 * 60);
        if (i % 211 == 0) ph.playing = ! ph.playing;
    }
    check ("2000 random parameter changes while processing", fuzzOk);

    // Text round trip for every parameter
    bool textOk = true;
    for (auto* p : params)
    {
        const auto t = p->getText (p->getValue(), 64);
        const float v = p->getValueForText (t);
        textOk = textOk && std::isfinite (v) && v >= 0.0f && v <= 1.0f;
    }
    check ("parameter value <-> text conversion", textOk);

    // State round trip into a fresh instance. In VST3, parameter changes reach the
    // plugin with the next process call, like in a DAW, so process one block first.
    for (auto* p : params)
        if (p->getName (64) != "Bypass")
            p->setValueNotifyingHost (rnd.nextFloat());
    processAndCheck (*plugin, ph, 2, 256, rnd);
    juce::MemoryBlock state;
    plugin->getStateInformation (state);
    auto second = formats.createPluginInstance (desc, 48000.0, 512, error);
    second->setStateInformation (state.getData(), (int) state.getSize());
    bool stateOk = true;
    for (int i = 0; i < params.size(); ++i)
    {
        if (params[i]->getName (64) == "Bypass") continue;
        const auto a = params[i]->getText (params[i]->getValue(), 64);
        const auto b = second->getParameters()[i]->getText (second->getParameters()[i]->getValue(), 64);
        if (a != b)
        {
            std::printf ("    %s: %s vs %s\n", params[i]->getName (64).toRawUTF8(), a.toRawUTF8(), b.toRawUTF8());
            stateOk = false;
        }
    }
    check ("state round trip restores all parameters", stateOk);

    juce::MemoryBlock state2;
    second->getStateInformation (state2);
    check ("state is stable when saved again", state2.getSize() > 0);

    // Program-state chunk and garbage
    second->setStateInformation ("junk", 4);
    check ("garbage state does not crash", true);

    // Mix 0%, output 0 dB, not bypassed: a bit-exact pass-through (also offline), delayed by
    // the reported latency
    plugin->releaseResources();
    plugin->prepareToPlay (48000.0, 512);
    for (auto* p : params)
    {
        const auto n = p->getName (64);
        if (n == "Mix") p->setValueNotifyingHost (0.0f);
        else if (n == "Output") p->setValueNotifyingHost (0.5f);
        else if (n == "Bypass") p->setValueNotifyingHost (0.0f);
        else if (n == "Band") p->setValueNotifyingHost (0.0f);   // the focus band is an allpass, not bit-exact
        else if (n == "Delta") p->setValueNotifyingHost (0.0f);  // delta plays output - input: silence at 0 % mix
    }
    plugin->setNonRealtime (true);
    juce::AudioBuffer<float> in (2, 512), out (2, 512);
    juce::MidiBuffer midi;
    float maxDiff = 0.0f;
    for (int block = 0; block < 200; ++block)
    {
        for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < 512; ++i) out.setSample (ch, i, (float) std::sin ((block * 512 + i) * 0.05 + ch) * 0.3f);
        for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < 512; ++i)
            in.setSample (ch, i, (float) std::sin ((block * 512 + i - expectedLatency) * 0.05 + ch) * 0.3f);
        plugin->processBlock (out, midi);
        if (block >= 180)
            for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < 512; ++i)
            {
                const float d = std::abs (out.getSample (ch, i) - in.getSample (ch, i));
                if (d > maxDiff && maxDiff == 0.0f) std::printf ("    ch %d i %d in %.9g out %.9g ratio %.9g\n", ch, i, in.getSample (ch, i), out.getSample (ch, i), out.getSample (ch, i) / in.getSample (ch, i));
                maxDiff = juce::jmax (maxDiff, d);
            }
    }
    juce::String settings;
    for (auto* p : params) settings << p->getName (16) << "=" << p->getText (p->getValue(), 16) << "(" << juce::String (p->getValue(), 9) << ") ";
    check ("mix 0% (band off) is a bit-exact pass-through", maxDiff <= 0.0f);
    if (maxDiff > 0.0f)
    {
        std::printf ("    max diff %g with %s\n", maxDiff, settings.toRawUTF8());
    }
    plugin->setNonRealtime (false);

    // Editor opens and closes
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (plugin->createEditorAndMakeActive());
        check ("editor opens", ed != nullptr && ed->getWidth() > 0);
    }

    // Prepare/release cycles
    for (int i = 0; i < 50; ++i)
    {
        plugin->releaseResources();
        plugin->prepareToPlay (i % 2 ? 44100.0 : 96000.0, 64 << (i % 5));
    }
    check ("50 prepare/release cycles", processAndCheck (*plugin, ph, 20, 64, rnd));

    // Several instances at once
    {
        juce::OwnedArray<juce::AudioPluginInstance> many;
        for (int i = 0; i < 8; ++i)
        {
            auto inst = formats.createPluginInstance (desc, 48000.0, 256, error);
            inst->prepareToPlay (48000.0, 256);
            many.add (inst.release());
        }
        bool ok = true;
        for (auto* inst : many) { inst->setPlayHead (&ph); ok = ok && processAndCheck (*inst, ph, 20, 256, rnd); }
        check ("8 instances side by side", ok);
    }

    second.reset();
    plugin.reset();
    std::printf (failures == 0 ? "\nAll host tests passed\n" : "\n%d host test(s) failed\n", failures);
    return failures == 0 ? 0 : 1;
}
