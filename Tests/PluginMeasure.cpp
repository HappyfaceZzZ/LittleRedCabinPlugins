// Runs a test signal through any VST3 effect and writes what came out, for comparing a
// Little Red Cabin effect with a reference plugin (analysis lives in tools/measure.py).
//
// Usage:
//   LrcMeasure <plugin.vst3> --list
//   LrcMeasure <plugin.vst3> <out.wav> [--tones | --noise=dBFS] [name=normalised 0..1 | name:text ...]
//
// The default signal is 25 s of mono white noise (left = right, -12 dBFS peak) at 48 kHz, after
// 2 s of silence for the plugin to settle; --noise sets another peak level. --tones plays sine
// steps for saturation measurements instead (see makeTones; layout in tools/measure_sat.py). out.wav has three float channels: the input,
// the left output and the right output, with the plugin's reported latency removed.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <cstdio>

namespace
{
    juce::AudioProcessorParameter* findParameter (juce::AudioPluginInstance& p, const juce::String& name)
    {
        for (auto* prm : p.getParameters())
            if (prm->getName (128).equalsIgnoreCase (name)) return prm;
        return nullptr;
    }

    // Normalised value for a text: matches the parameter's own step texts first (some plugins
    // do not implement getValueForText), then falls back to the plugin's parser.
    float valueForText (juce::AudioProcessorParameter& prm, const juce::String& text)
    {
        const int n = prm.getNumSteps();
        if (n > 1 && n <= 1000)
            for (int k = 0; k < n; ++k)
            {
                const float v = (float) k / (float) (n - 1);
                if (prm.getText (v, 64).trim().equalsIgnoreCase (text.trim())) return v;
            }
        return prm.getValueForText (text);
    }

    // Sine steps: for 100 Hz, 1 kHz and 5 kHz, levels -36..0 dBFS in 6 dB steps, each 0.5 s with
    // 0.1 s of silence after it; then a 1 kHz level jump -24 / -6 / -24 dBFS of 1 s each.
    void makeTones (juce::AudioBuffer<float>& in, int start, double sr)
    {
        int pos = start;
        auto tone = [&] (double hz, double db, double seconds, double gapSeconds)
        {
            const float amp = juce::Decibels::decibelsToGain ((float) db);
            const int n = (int) (seconds * sr);
            for (int i = 0; i < n && pos + i < in.getNumSamples(); ++i)
                in.setSample (0, pos + i, amp * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / sr));
            pos += n + (int) (gapSeconds * sr);
        };
        for (double hz : { 100.0, 1000.0, 5000.0 })
            for (int db = -36; db <= 0; db += 6) tone (hz, db, 0.5, 0.1);
        tone (1000.0, -24.0, 1.0, 0.0);
        tone (1000.0, -6.0, 1.0, 0.0);
        tone (1000.0, -24.0, 1.0, 0.0);
    }

    void listParameters (juce::AudioPluginInstance& p)
    {
        for (auto* prm : p.getParameters())
        {
            juce::String steps;
            const int n = prm->getNumSteps();
            if (n > 1 && n < 40)
                for (int k = 0; k < n; ++k)
                    steps << (k ? " | " : "") << prm->getText ((float) k / (float) (n - 1), 32);
            std::printf ("  %-28s = %-12s (%.4f)%s%s\n", prm->getName (128).toRawUTF8(),
                         prm->getText (prm->getValue(), 32).toRawUTF8(), prm->getValue(),
                         steps.isNotEmpty() ? "  choices: " : "", steps.toRawUTF8());
        }
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 3) { std::printf ("usage: LrcMeasure <plugin.vst3> --list | <out.wav> [--tones | --noise=dBFS] [name=value | name:text ...]\n"); return 2; }

    juce::AudioPluginFormatManager formats;
    juce::addDefaultFormatsToManager (formats);
    juce::OwnedArray<juce::PluginDescription> found;
    juce::VST3PluginFormat vst3;
    vst3.findAllTypesForFile (found, juce::String (argv[1]));
    if (found.isEmpty()) { std::printf ("no plugin in %s\n", argv[1]); return 1; }

    constexpr double sr = 48000.0;
    constexpr int block = 512;
    juce::String error;
    auto plugin = formats.createPluginInstance (*found[0], sr, block, error);
    if (plugin == nullptr) { std::printf ("could not load: %s\n", error.toRawUTF8()); return 1; }
    std::printf ("plugin: %s (%s)\n", found[0]->name.toRawUTF8(), found[0]->manufacturerName.toRawUTF8());

    auto layout = plugin->getBusesLayout();
    if (layout.inputBuses.size() > 0)  layout.inputBuses.getReference (0)  = juce::AudioChannelSet::stereo();
    if (layout.outputBuses.size() > 0) layout.outputBuses.getReference (0) = juce::AudioChannelSet::stereo();
    plugin->setBusesLayout (layout);
    plugin->setRateAndBufferSizeDetails (sr, block);
    plugin->prepareToPlay (sr, block);

    if (juce::String (argv[2]) == "--list") { listParameters (*plugin); return 0; }

    bool tones = false;
    float noisePeak = 0.25f;
    for (int a = 3; a < argc; ++a)
    {
        const juce::String arg (argv[a]);
        if (arg == "--tones") { tones = true; continue; }
        if (arg.startsWith ("--noise=")) { noisePeak = juce::Decibels::decibelsToGain (arg.fromFirstOccurrenceOf ("=", false, false).getFloatValue()); continue; }
        const bool asText = arg.containsChar (':') && ! arg.containsChar ('=');
        const auto name = asText ? arg.upToFirstOccurrenceOf (":", false, false) : arg.upToFirstOccurrenceOf ("=", false, false);
        const auto value = asText ? arg.fromFirstOccurrenceOf (":", false, false) : arg.fromFirstOccurrenceOf ("=", false, false);
        auto* prm = findParameter (*plugin, name);
        if (prm == nullptr) { std::printf ("unknown parameter: %s\n", name.toRawUTF8()); return 1; }
        prm->setValueNotifyingHost (asText ? valueForText (*prm, value) : value.getFloatValue());
        std::printf ("  set %s -> %s\n", name.toRawUTF8(), prm->getText (prm->getValue(), 32).toRawUTF8());
    }

    const int latency = plugin->getLatencySamples();
    const int settle = (int) (2.0 * sr), length = (int) (25.0 * sr);
    const int total = settle + length + latency + block;
    const int channels = juce::jmax (2, plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels());
    juce::AudioBuffer<float> in (1, total), out (2, total), buf (channels, block);
    juce::Random rnd (1234);
    in.clear();
    if (tones) makeTones (in, settle, sr);
    else for (int i = settle; i < total; ++i) in.setSample (0, i, (rnd.nextFloat() * 2.0f - 1.0f) * noisePeak);

    juce::MidiBuffer midi;
    for (int pos = 0; pos + block <= total; pos += block)
    {
        buf.clear();
        for (int ch = 0; ch < 2; ++ch) buf.copyFrom (ch, 0, in, 0, pos, block);
        plugin->processBlock (buf, midi);
        for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, buf, juce::jmin (ch, buf.getNumChannels() - 1), 0, block);
    }

    juce::AudioBuffer<float> result (3, length);
    result.copyFrom (0, 0, in, 0, settle, length);
    for (int ch = 0; ch < 2; ++ch) result.copyFrom (ch + 1, 0, out, ch, settle + latency, length);

    const juce::File file (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[2])));
    file.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> stream (file.createOutputStream());
    auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (3)
                                                   .withBitsPerSample (32)
                                                   .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
    if (writer == nullptr) { std::printf ("cannot write %s\n", argv[2]); return 1; }
    writer->writeFromAudioSampleBuffer (result, 0, length);
    std::printf ("latency %d samples, wrote %s\n", latency, file.getFullPathName().toRawUTF8());
    return 0;
}
