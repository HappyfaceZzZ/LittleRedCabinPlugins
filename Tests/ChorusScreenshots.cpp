// Renders the Krusning (chorus) UI to PNG at 2x for review and documentation.
// Usage: ChorusScreenshots <output folder>

#include "Plugins/Chorus/PluginProcessor.h"
#include "Plugins/Chorus/PluginEditor.h"
#include "Effects/Chorus/ChorusCompactEditor.h"
#include "Shared/UI/Logotype.h"
#include "Shared/UI/RandomizeControl.h"
#include <cstdio>

namespace
{
    void playAudio (ChorusAudioProcessor& p, double seconds)
    {
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer midi;
        juce::Random rnd (1);
        const int blocks = (int) (seconds * 48000.0 / 512.0);
        for (int k = 0; k < blocks; ++k)
        {
            for (int i = 0; i < 512; ++i)
            {
                const float s = 0.35f * std::sin ((float) (k * 512 + i) * 0.031f) + 0.08f * (rnd.nextFloat() - 0.5f);
                b.setSample (0, i, s);
                b.setSample (1, i, s * 0.9f);
            }
            p.processBlock (b, midi);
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



    // The logo lockup exactly as the plugin header draws it (icon + three-line logotype),
    // on a transparent background, for the README and other documents.
    void saveLogoLockup (const juce::File& file, juce::Colour colour)
    {
        namespace lt = lrc::ui::logotype;
        const float iconH = 240.0f, typeH = iconH * 0.78f, pad = 8.0f;
        const float typeX = pad + iconH * 0.98f + iconH * 0.16f;
        float typeW = 0.0f;
        lt::build (typeH, lt::Style {}, &typeW);
        juce::Image img (juce::Image::ARGB, (int) std::ceil (typeX + typeW + pad), (int) (iconH + 2 * pad), true);
        {
            juce::Graphics g (img);
            lrc::ui::theme::drawBrandIcon (g, { pad, pad, iconH * 0.98f, iconH }, colour);
            lt::draw (g, { typeX, pad + (iconH - typeH) * 0.5f }, typeH, lt::Style {}, colour);
        }
        file.deleteFile();
        juce::FileOutputStream out (file);
        juce::PNGImageFormat().writeImageToStream (img, out);
        std::printf ("wrote %s\n", file.getFullPathName().toRawUTF8());
    }

    // Sheet comparing logotype styles: hand-drawn icon + geometric three-line type.
    void saveLogoVariants (const juce::File& file)
    {
        namespace lt = lrc::ui::logotype;
        struct V { const char* name; lt::Style style; };
        const V variants[] = {
            { "light, left",     { 0.10f, 0.30f, 0.62f, false } },
            { "regular, left",   { 0.14f, 0.30f, 0.62f, false } },
            { "light, justified",   { 0.10f, 0.30f, 0.62f, true } },
            { "regular, justified", { 0.14f, 0.30f, 0.62f, true } },
        };
        const int cellW = 560, cellH = 300;
        juce::Image img (juce::Image::ARGB, cellW * 2, cellH * 2 + 140, true);
        {   // the Graphics must be gone before the image is saved (Direct2D draws on flush)
        juce::Graphics g (img);
        g.fillAll (lrc::ui::theme::background);
        for (int i = 0; i < 4; ++i)
        {
            const auto cell = juce::Rectangle<float> ((float) (i % 2) * cellW, (float) (i / 2) * cellH, (float) cellW, (float) cellH).reduced (40.0f);
            const float h = 150.0f;
            const auto iconArea = juce::Rectangle<float> (cell.getX(), cell.getY(), h * 0.98f, h);
            lrc::ui::theme::drawBrandIcon (g, iconArea, lrc::ui::theme::textPrimary);
            const float typeH = h * 0.78f;
            lt::draw (g, { iconArea.getRight() + h * 0.16f, cell.getY() + (h - typeH) * 0.5f }, typeH, variants[i].style, lrc::ui::theme::textPrimary);
            g.setColour (lrc::ui::theme::textSecondary);
            g.setFont (lrc::ui::theme::mono (13.0f));
            g.drawText (juce::String (i + 1) + ". " + variants[i].name, cell.withTop (cell.getY() + h + 20.0f).withHeight (20.0f), juce::Justification::left);
        }
        // Small sizes: header height (50 px) and a module title (28 px), regular/left
        float x = 40.0f;
        for (float h : { 50.0f, 28.0f })
        {
            const float y = (float) cellH * 2 + 30.0f;
            lrc::ui::theme::drawBrandIcon (g, { x, y, h * 0.98f, h }, lrc::ui::theme::textPrimary);
            const float w = lt::draw (g, { x + h * 1.14f, y + h * 0.11f }, h * 0.78f, variants[1].style, lrc::ui::theme::textPrimary);
            x += h * 1.14f + w + 80.0f;
        }
        }
        file.deleteFile();
        juce::FileOutputStream out (file);
        juce::PNGImageFormat().writeImageToStream (img, out);
        std::printf ("wrote %s\n", file.getFullPathName().toRawUTF8());
    }

    void setParam (ChorusAudioProcessor& p, const char* id, float v)
    {
        auto* prm = p.getState().getParameter (id);
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File outDir { juce::String (argc > 1 ? argv[1] : "screenshots") };
    outDir.createDirectory();
    saveLogoVariants (outDir.getChildFile ("logo_variants.png"));
    saveLogoLockup (outDir.getChildFile ("logo.png"), lrc::ui::theme::textPrimary);
    saveLogoLockup (outDir.getChildFile ("logo_dark.png"), lrc::ui::theme::background);

    ChorusAudioProcessor p (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("LRCChorusShots"));
    p.prepareToPlay (48000.0, 512);
    p.getPresets().loadPreset (p.getPresets().indexOf ("Soft Focus"));

    const char* names[] = { "classic", "ensemble", "dimension" };
    for (int a = 0; a < 3; ++a)
    {
        setParam (p, "algorithm", (float) a);
        // Dimension: buttons 1 and 3 in
        setParam (p, "dim1", a == 2 ? 1.0f : 0.0f);
        setParam (p, "dim3", a == 2 ? 1.0f : 0.0f);
        playAudio (p, 1.5);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (1000, 600);
        auto* pe = dynamic_cast<ChorusPluginEditor*> (ed.get());
        for (int i = 0; i < 20; ++i) { pe->getChorusEditor().getVisualizer().advance (1.0 / 60.0); pe->getFooter().updateMeters (1.0f / 30.0f); }
        pe->getChorusEditor().refreshStates();
        save (*ed, outDir.getChildFile (juce::String ("krusning-v2-") + names[a] + ".png"));
    }

    // Advanced section open
    setParam (p, "algorithm", 0.0f);
    p.setAdvancedOpen (true);
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (1000, 600);
        auto* pe = dynamic_cast<ChorusPluginEditor*> (ed.get());
        playAudio (p, 0.5);
        for (int i = 0; i < 20; ++i) { pe->getChorusEditor().getVisualizer().advance (1.0 / 60.0); pe->getFooter().updateMeters (1.0f / 30.0f); }
        save (*ed, outDir.getChildFile ("krusning-v2-advanced.png"));
    }
    p.setAdvancedOpen (false);

    // Focus band on (Ensemble on 400 Hz - 4 kHz)
    setParam (p, "algorithm", 1.0f);
    setParam (p, "bandOn", 1.0f);
    setParam (p, "bandLow", 400.0f);
    setParam (p, "bandHigh", 4000.0f);
    {
        playAudio (p, 1.0);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (1000, 600);
        auto* pe = dynamic_cast<ChorusPluginEditor*> (ed.get());
        for (int i = 0; i < 20; ++i) { pe->getChorusEditor().getVisualizer().advance (1.0 / 60.0); pe->getFooter().updateMeters (1.0f / 30.0f); }
        save (*ed, outDir.getChildFile ("krusning-v2-band.png"));
    }
    setParam (p, "bandOn", 0.0f);
    setParam (p, "algorithm", 0.0f);

    // The Randomize menu (its rows, as the popup shows them)
    {
        lrc::ui::RandomizeControl::Model rm;
        rm.profileNames = [&] { juce::StringArray n; for (auto& pr : p.getInfo().profiles) n.add (pr.name); return n; };
        rm.profileDescriptions = [&] { juce::StringArray d; for (auto& pr : p.getInfo().profiles) d.add (pr.description); return d; };
        rm.profileIndex = [] { return 0; };
        rm.intensity = [] { return 0.75f; };
        auto menu = lrc::ui::RandomizeControl::createMenuPreview (rm);
        save (*menu, outDir.getChildFile ("krusning-v2-randomize-menu.png"));
    }

    // Compact module on a canvas-coloured background with whitespace around it
    {
        juce::Component canvas;
        canvas.setSize (320, 440);
        {
            lrc::chorus::ChorusCompactEditor compact (p.getUiContext(), p.getDsp().getVisualState());
            canvas.addAndMakeVisible (compact);
            compact.setBounds (40, 40, 240, 360);
            for (int i = 0; i < 20; ++i) compact.getVisualizer().advance (1.0 / 60.0);
            struct Bg : juce::Component { void paint (juce::Graphics& g) override { g.fillAll (lrc::ui::theme::background); } } bg;
            canvas.addAndMakeVisible (bg);
            bg.setBounds (canvas.getLocalBounds());
            bg.toBack();
            save (canvas, outDir.getChildFile ("krusning-v2-compact.png"));
        }
    }
    return 0;
}
