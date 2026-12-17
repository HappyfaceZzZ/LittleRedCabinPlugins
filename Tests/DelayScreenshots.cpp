// Renders the Eko (delay) UI to PNG at 2x for review and documentation.
// Usage: DelayScreenshots <output folder>

#include "Plugins/Delay/PluginProcessor.h"
#include "Plugins/Delay/PluginEditor.h"
#include "Effects/Delay/DelayCompactEditor.h"
#include <cstdio>

namespace
{
    // 120 bpm, playing: synced presets show their note values
    struct PlayHead : juce::AudioPlayHead
    {
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo p;
            p.setIsPlaying (true);
            p.setBpm (120.0);
            return p;
        }
    };

    // Short plucks (a decaying 330 Hz tone every 0.6 s), played while the display runs
    // at 60 fps, so the repeats light up as they come round.
    void play (DelayAudioProcessor& p, double seconds, lrc::delay::DelayVisualizer* viz = nullptr,
               lrc::plugin::EffectPluginEditor* editor = nullptr)
    {
        juce::AudioBuffer<float> b (2, 400);
        juce::MidiBuffer midi;
        const int frames = (int) (seconds * 60.0);   // 800 samples per frame at 48 kHz
        for (int f = 0; f < frames; ++f)
        {
            for (int half = 0; half < 2; ++half)
            {
                for (int i = 0; i < 400; ++i)
                {
                    const int n = f * 800 + half * 400 + i;
                    const int sinceHit = n % 28800;
                    const float env = std::exp (-(float) sinceHit / 2400.0f);
                    const float s = 0.45f * env * std::sin ((float) n * 2.0f * juce::MathConstants<float>::pi * 330.0f / 48000.0f);
                    b.setSample (0, i, s);
                    b.setSample (1, i, s * 0.92f);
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

    void setParam (DelayAudioProcessor& p, const char* id, float v)
    {
        auto* prm = p.getState().getParameter (id);
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    }

    void shoot (DelayAudioProcessor& p, const juce::File& file, double seconds = 2.2, bool filterTab = false)
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (1200, 600);
        auto* pe = dynamic_cast<DelayPluginEditor*> (ed.get());
        pe->getDelayEditor().showFilterTab (filterTab);
        pe->getDelayEditor().refreshStates();
        play (p, seconds, &pe->getDelayEditor().getVisualizer(), pe);
        pe->getDelayEditor().refreshStates();
        save (*ed, file);
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir { juce::String (argc > 1 ? argv[1] : "screenshots") };
    outDir.createDirectory();

    DelayAudioProcessor p (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("LRCDelayShots"));
    p.prepareToPlay (48000.0, 400);
    PlayHead playHead;
    p.setPlayHead (&playHead);
    auto& pm = p.getPresets();

    // One preset per algorithm
    pm.loadPreset (pm.indexOf ("Cassette Memory"));
    shoot (p, outDir.getChildFile ("eko-v3-tape.png"));
    pm.loadPreset (pm.indexOf ("Ping Pong Garden"));
    shoot (p, outDir.getChildFile ("eko-v3-digital.png"));
    pm.loadPreset (pm.indexOf ("Fog Bank"));
    shoot (p, outDir.getChildFile ("eko-v3-diffuse.png"));

    // Advanced section open (Wide Keys: offset L/R)
    pm.loadPreset (pm.indexOf ("Wide Keys"));
    setParam (p, "duck", 35.0f);
    p.setAdvancedOpen (true);
    shoot (p, outDir.getChildFile ("eko-v3-advanced.png"));
    p.setAdvancedOpen (false);

    // The FILTER tab (1.1): the loop filter of Crushed Tape, with its next passes
    pm.loadPreset (pm.indexOf ("Crushed Tape"));
    setParam (p, "highCut", 6000.0f);
    shoot (p, outDir.getChildFile ("eko-v3-filter.png"), 1.0, true);

    // Shimmer (1.1): Shift +12, advanced open on the FILTER tab
    pm.loadPreset (pm.indexOf ("Shimmer Climb"));
    p.setAdvancedOpen (true);
    shoot (p, outDir.getChildFile ("eko-v3-shimmer.png"), 2.2, true);
    p.setAdvancedOpen (false);

    // Focus band on (Space Echo Dub on 300 Hz - 3 kHz) and frozen
    pm.loadPreset (pm.indexOf ("Space Echo Dub"));
    setParam (p, "bandOn", 1.0f);
    setParam (p, "bandLow", 300.0f);
    setParam (p, "bandHigh", 3000.0f);
    shoot (p, outDir.getChildFile ("eko-v3-band.png"));
    setParam (p, "freeze", 1.0f);
    shoot (p, outDir.getChildFile ("eko-v3-frozen.png"), 1.0);
    setParam (p, "freeze", 0.0f);
    setParam (p, "bandOn", 0.0f);

    // Compact module on a canvas-coloured background with whitespace around it
    pm.loadPreset (pm.indexOf ("Dotted Eighth"));
    {
        juce::Component canvas;
        canvas.setSize (320, 440);
        lrc::delay::DelayCompactEditor compact (p.getUiContext(), p.getDsp().getVisualState());
        canvas.addAndMakeVisible (compact);
        compact.setBounds (40, 40, 240, 360);
        play (p, 2.2, &compact.getVisualizer());
        juce::Timer::callPendingTimersSynchronously();
        struct Bg : juce::Component { void paint (juce::Graphics& g) override { g.fillAll (lrc::ui::theme::background); } } bg;
        canvas.addAndMakeVisible (bg);
        bg.setBounds (canvas.getLocalBounds());
        bg.toBack();
        save (canvas, outDir.getChildFile ("eko-v3-compact.png"));
    }
    return 0;
}
