// Renders the Brasa (saturator) UI to PNG at 2x for review and documentation.
// Usage: SaturatorScreenshots <output folder>

#include "Plugins/Saturator/PluginProcessor.h"
#include "Plugins/Saturator/PluginEditor.h"
#include <cstdio>

namespace
{
    // A plucked bass-guitar-like note (110 Hz with a few partials, decaying) every
    // 0.6 s, played while the display runs at 60 fps.
    void play (SaturatorAudioProcessor& p, double seconds, lrc::saturator::SaturatorVisualizer* viz = nullptr,
               lrc::plugin::EffectPluginEditor* editor = nullptr)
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
                    const float env = std::exp (-(float) (n % 28800) / 9000.0f);
                    const float s = 0.42f * env * (std::sin (twoPi * 110.0f * t) + 0.35f * std::sin (twoPi * 220.0f * t)
                                                   + 0.2f * std::sin (twoPi * 330.0f * t));
                    b.setSample (0, i, s);
                    b.setSample (1, i, s * 0.95f);
                }
                p.processBlock (b, midi);
            }
            if (viz != nullptr) viz->advance (1.0 / 60.0);
            if (editor != nullptr && f % 2 == 0) editor->getFooter().updateMeters (1.0f / 30.0f);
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

    void setParam (SaturatorAudioProcessor& p, const char* id, float v)
    {
        auto* prm = p.getState().getParameter (id);
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    }

    void shoot (SaturatorAudioProcessor& p, const juce::File& file, double seconds = 1.2)
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (1200, 600);
        auto* pe = dynamic_cast<SaturatorPluginEditor*> (ed.get());
        pe->getSaturatorEditor().refreshStates();
        play (p, seconds, &pe->getSaturatorEditor().getVisualizer(), pe);
        pe->getSaturatorEditor().refreshStates();
        save (*ed, file);
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir { juce::String (argc > 1 ? argv[1] : "screenshots") };
    outDir.createDirectory();

    SaturatorAudioProcessor p (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("LRCSaturatorShots"));
    p.prepareToPlay (48000.0, 400);
    auto& pm = p.getPresets();

    // One preset per type
    const std::pair<const char*, const char*> shots[] {
        { "Tape Bus", "brasa-v2-tape.png" }, { "Warm Glow", "brasa-v2-tube.png" }, { "Bass Weight", "brasa-v2-iron.png" },
        { "Snare Smack", "brasa-v2-clip.png" }, { "Kitchen Phone", "brasa-v2-phone.png" }, { "Chainsaw", "brasa-v2-saw.png" },
    };
    for (auto& [preset, name] : shots)
    {
        pm.loadPreset (pm.indexOf (preset));
        shoot (p, outDir.getChildFile (name));
    }

    // Advanced section open
    pm.loadPreset (pm.indexOf ("Vocal Velvet"));
    p.setAdvancedOpen (true);
    shoot (p, outDir.getChildFile ("brasa-v2-advanced.png"));
    p.setAdvancedOpen (false);

    // Focus band on
    pm.loadPreset (pm.indexOf ("Amp Edge"));
    setParam (p, "bandOn", 1.0f);
    setParam (p, "bandLow", 250.0f);
    setParam (p, "bandHigh", 4000.0f);
    shoot (p, outDir.getChildFile ("brasa-v2-band.png"));
    return 0;
}
