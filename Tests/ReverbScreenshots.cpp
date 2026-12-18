// Renders the Norrsken (reverb) UI to PNG at 2x for review and documentation.
// Usage: ReverbScreenshots <output folder>

#include "Plugins/Reverb/PluginProcessor.h"
#include "Plugins/Reverb/PluginEditor.h"
#include <cstdio>

namespace
{
    // A soft electric-piano-like chord (A minor, a few partials, decaying) every 2 s,
    // played while the display runs at 60 fps.
    void play (ReverbAudioProcessor& p, double seconds, lrc::reverb::ReverbVisualizer* viz = nullptr,
               ReverbPluginEditor* editor = nullptr)
    {
        juce::AudioBuffer<float> b (2, 400);
        juce::MidiBuffer midi;
        const int frames = (int) (seconds * 60.0);
        constexpr float twoPi = juce::MathConstants<float>::twoPi;
        for (int f = 0; f < frames; ++f)
        {
            for (int half = 0; half < 2; ++half)
            {
                for (int i = 0; i < 400; ++i)
                {
                    const int n = f * 800 + half * 400 + i;
                    const float t = (float) n / 48000.0f;
                    const float env = std::exp (-(float) (n % 96000) / 30000.0f) * (n % 96000 < 2000 ? (float) (n % 96000) / 2000.0f : 1.0f);
                    float s = 0.0f;
                    for (float hz : { 220.0f, 261.6f, 329.6f })
                        s += std::sin (twoPi * hz * t) + 0.3f * std::sin (twoPi * 2.0f * hz * t);
                    b.setSample (0, i, 0.12f * env * s);
                    b.setSample (1, i, 0.11f * env * s);
                }
                p.processBlock (b, midi);
            }
            if (viz != nullptr) viz->advance (1.0 / 60.0);
            if (editor != nullptr && f % 2 == 0)
            {
                editor->getFooter().updateMeters (1.0f / 30.0f);
                editor->updateSky (1.0 / 30.0);   // the curtains drift while the chord rings
            }
        }
    }

    void save (juce::Component& c, const juce::File& file)
    {
        const auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 2.0f);
        file.deleteFile();
        juce::FileOutputStream out (file);
        juce::PNGImageFormat().writeImageToStream (img, out);
        std::printf ("wrote %s\n", file.getFullPathName().toRawUTF8());
    }

    void setParam (ReverbAudioProcessor& p, const char* id, float v)
    {
        auto* prm = p.getState().getParameter (id);
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    }

    void shoot (ReverbAudioProcessor& p, const juce::File& file, double seconds = 1.5)
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (1200, 600);
        auto* pe = dynamic_cast<ReverbPluginEditor*> (ed.get());
        pe->getReverbEditor().refreshStates();
        play (p, seconds, &pe->getReverbEditor().getVisualizer(), pe);
        pe->updateSky (0.0, true);   // day or night as the knob says, not half-way
        pe->getReverbEditor().refreshStates();
        save (*ed, file);
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir { juce::String (argc > 1 ? argv[1] : "screenshots") };
    outDir.createDirectory();

    ReverbAudioProcessor p (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("LRCReverbShots"));
    p.prepareToPlay (48000.0, 400);
    auto& pm = p.getPresets();

    // One preset per mode
    const std::pair<const char*, const char*> shots[] {
        { "Northern Lights", "norrsken-v2-shimmer.png" }, { "Slow Bloom", "norrsken-v2-bloom.png" },
        { "Endless Haze", "norrsken-v2-cloud.png" }, { "Distant Choir", "norrsken-v2-chorale.png" },
        { "Volume Swell", "norrsken-v2-swell.png" }, { "Echo Galaxy", "norrsken-v2-echo.png" },
    };
    for (auto& [preset, name] : shots)
    {
        pm.loadPreset (pm.indexOf (preset));
        shoot (p, outDir.getChildFile (name));
    }

    // The Aurora knob from day to night, on one preset
    for (int a : { 0, 30, 70, 100 })
    {
        pm.loadPreset (pm.indexOf ("Northern Lights"));
        setParam (p, "glow", (float) a);
        shoot (p, outDir.getChildFile ("norrsken-v2-aurora-" + juce::String (a) + ".png"));
    }

    // Advanced section open
    pm.loadPreset (pm.indexOf ("Soft Halo"));
    p.setAdvancedOpen (true);
    shoot (p, outDir.getChildFile ("norrsken-v2-advanced.png"));
    p.setAdvancedOpen (false);

    // Frozen
    pm.loadPreset (pm.indexOf ("Glass Cathedral"));
    play (p, 1.0);
    setParam (p, "freeze", 1.0f);
    shoot (p, outDir.getChildFile ("norrsken-v2-freeze.png"));
    setParam (p, "freeze", 0.0f);
    return 0;
}
