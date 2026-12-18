// Plugin-level tests for the Reverb (Norrsken): parameters, tail, presets, A/B,
// randomize + undo, locks, Freeze as a performance switch, state, buses and the
// editor (mode column, knobs, display).
// Usage: ReverbPluginTest

#include "Plugins/Reverb/PluginProcessor.h"
#include "Plugins/Reverb/PluginEditor.h"
#include <cstdio>

using namespace lrc;

namespace
{
    int failures = 0, checks = 0;
    void check (const juce::String& name, bool ok, const juce::String& detail = {})
    {
        ++checks;
        std::printf ("%-70s %s %s\n", name.toRawUTF8(), ok ? "OK" : "FAIL", detail.toRawUTF8());
        if (! ok) ++failures;
    }

    float value (ReverbAudioProcessor& p, const char* id)
    {
        auto* prm = p.getState().getParameter (id);
        return prm->convertFrom0to1 (prm->getValue());
    }
    void setValue (ReverbAudioProcessor& p, const char* id, float v)
    {
        auto* prm = p.getState().getParameter (id);
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    }
    void flushTimers()
    {
        juce::Thread::sleep (60);
        juce::Timer::callPendingTimersSynchronously();
    }

    bool processFinite (ReverbAudioProcessor& p, int channels, int blocks, int size)
    {
        juce::AudioBuffer<float> b (channels, size);
        juce::MidiBuffer midi;
        juce::Random rnd (3);
        for (int k = 0; k < blocks; ++k)
        {
            for (int c = 0; c < channels; ++c)
                for (int i = 0; i < size; ++i) b.setSample (c, i, rnd.nextFloat() - 0.5f);
            p.processBlock (b, midi);
            for (int c = 0; c < channels; ++c)
                for (int i = 0; i < size; ++i) if (! std::isfinite (b.getSample (c, i))) return false;
        }
        return true;
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    const auto presetDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("LRCReverbTestPresets");
    presetDir.deleteRecursively();

    auto proc = std::make_unique<ReverbAudioProcessor> (presetDir);
    auto& p = *proc;
    p.prepareToPlay (48000.0, 512);

    // --- Parameters --------------------------------------------------------------------
    {
        const juce::StringArray expected { "mode", "decay", "size", "glow", "air", "mix", "preDelay", "lowCut", "duck", "freeze",
                                           "output", "bandOn", "bandLow", "bandHigh", "bandSolo", "autoGain", "bypass", "delta" };
        juce::StringArray ids;
        for (auto* prm : p.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm)) ids.add (r->getParameterID());
        check ("parameter ids are the stable set, in order", ids == expected, ids.joinIntoString (","));
        check ("defaults: Shimmer, decay 4.5 s, size 60, glow 50, air 20, mix 35, pre-delay 20 ms, low cut 80 Hz",
               value (p, "mode") == 0.0f && std::abs (value (p, "decay") - 4.5f) < 1e-3f && std::abs (value (p, "size") - 60.0f) < 1e-3f
               && std::abs (value (p, "glow") - 50.0f) < 1e-3f && std::abs (value (p, "air") - 20.0f) < 1e-3f
               && std::abs (value (p, "mix") - 35.0f) < 1e-3f && std::abs (value (p, "preDelay") - 20.0f) < 1e-3f
               && std::abs (value (p, "lowCut") - 80.0f) < 0.05f && value (p, "freeze") == 0.0f);
        check ("mode names as the host sees them", p.getState().getParameter ("mode")->getCurrentValueAsText() == "Shimmer"
               && p.getState().getParameter ("mode")->getText (1.0f, 32) == "Echo");
        check ("bypass parameter is reported to the host", p.getBypassParameter() == p.getState().getParameter ("bypass"));
        const double tail = p.getTailLengthSeconds();
        check ("no latency, a tail as long as the decay", p.getLatencySamples() == 0 && tail >= 4.5 && tail < 60.0, juce::String (tail));
        // (the values reach the DSP with the next block, as in a host)
        setValue (p, "freeze", 1.0f);
        check ("Freeze reports an infinite tail", processFinite (p, 2, 2, 512) && std::isinf (p.getTailLengthSeconds()));
        setValue (p, "freeze", 0.0f);
        check ("unfrozen: a finite tail again", processFinite (p, 2, 2, 512) && std::isfinite (p.getTailLengthSeconds()));
    }

    // --- Buses ---------------------------------------------------------------------------
    {
        juce::AudioProcessor::BusesLayout monoStereo;
        monoStereo.inputBuses.add (juce::AudioChannelSet::mono()); monoStereo.outputBuses.add (juce::AudioChannelSet::stereo());
        auto m = std::make_unique<ReverbAudioProcessor> (presetDir);
        m->setBusesLayout (monoStereo);
        m->prepareToPlay (44100.0, 256);
        juce::AudioBuffer<float> b (2, 256);
        juce::MidiBuffer midi;
        bool ok = true;
        for (int k = 0; k < 200; ++k)
        {
            b.clear();
            for (int i = 0; i < 256; ++i) b.setSample (0, i, std::sin ((k * 256 + i) * 0.03f) * 0.5f);
            m->processBlock (b, midi);
            for (int i = 0; i < 256; ++i) ok &= std::isfinite (b.getSample (1, i));
        }
        check ("mono in / stereo out: both channels get the sound", ok && b.getRMSLevel (1, 0, 256) > 0.05f);
        check ("stereo processing stays finite", processFinite (p, 2, 100, 512));
    }

    // --- Mix 0% is the input, bit for bit ------------------------------------------------------
    {
        auto q = std::make_unique<ReverbAudioProcessor> (presetDir);
        juce::Random rnd (11);
        for (auto* prm : q->getParameters()) prm->setValueNotifyingHost (rnd.nextFloat());
        for (auto* id : { "mix", "bandOn", "bypass", "delta", "freeze" }) q->getState().getParameter (id)->setValueNotifyingHost (0.0f);
        q->getState().getParameter ("output")->setValueNotifyingHost (0.5f);   // 0 dB
        q->prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer midi;
        float maxDiff = 0.0f;
        for (int block = 0; block < 40; ++block)
        {
            for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < 512; ++k) b.setSample (ch, k, (float) std::sin ((block * 512 + k) * 0.05 + ch) * 0.3f);
            juce::AudioBuffer<float> in (b);
            q->processBlock (b, midi);
            for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < 512; ++k) maxDiff = juce::jmax (maxDiff, std::abs (b.getSample (ch, k) - in.getSample (ch, k)));
        }
        check ("mix 0% with random other settings: the input, bit-exact", maxDiff == 0.0f, juce::String (maxDiff));
    }

    // --- Presets -------------------------------------------------------------------------
    auto& pm = p.getPresets();
    {
        check ("at least 15 factory presets", pm.getNumPresets() >= 15, juce::String (pm.getNumPresets()));
        const int idx = pm.indexOf ("Soft Halo");
        pm.loadPreset (idx);
        check ("loading a factory preset sets its values",
               value (p, "mode") == 0.0f && std::abs (value (p, "decay") - 3.5f) < 1e-3f && std::abs (value (p, "duck") - 35.0f) < 1e-3f
               && std::abs (value (p, "preDelay") - 50.0f) < 0.05f && ! pm.isModified());
        check ("missing values in a preset fall back to defaults", std::abs (value (p, "lowCut") - 80.0f) < 0.05f);
        setValue (p, "glow", 20.0f);
        check ("changing a value marks the preset modified", pm.isModified());
        setValue (p, "glow", 30.0f);
        check ("changing it back clears the modified mark", ! pm.isModified());

        setValue (p, "freeze", 1.0f);
        check ("Freeze does not mark the preset modified", ! pm.isModified());
        pm.loadPreset (pm.indexOf ("Slow Bloom"));
        check ("loading a preset leaves Freeze alone (a performance switch)", value (p, "freeze") == 1.0f && value (p, "mode") == 1.0f);
        setValue (p, "freeze", 0.0f);

        setValue (p, "air", -33.0f);
        juce::String error;
        const bool saved = pm.saveUserPreset ("My Norrsken Preset", &error);
        const auto file = presetDir.getChildFile ("My Norrsken Preset.lrcpreset");
        check ("save user preset writes a file", saved && file.existsAsFile(), error);
        setValue (p, "air", 10.0f);
        pm.loadPreset (pm.indexOf ("My Norrsken Preset"));
        check ("user preset recalls its values", std::abs (value (p, "air") + 33.0f) < 0.01f);
        const auto xml = file.loadFileAsString();
        check ("preset file is versioned XML for lrc.reverb", xml.contains ("effect=\"lrc.reverb\"") && xml.contains ("effectVersion=\"1\""));
        check ("preset files never store bypass, delta or freeze",
               ! xml.contains ("id=\"bypass\"") && ! xml.contains ("id=\"delta\"") && ! xml.contains ("id=\"freeze\""));
        check ("presets of other effects are rejected",
               ! pm.fromXmlString ("<LittleRedCabinPreset format=\"1\" effect=\"lrc.delay\" name=\"X\"/>").has_value());
        check ("delete user preset", pm.deleteUserPreset (pm.indexOf ("My Norrsken Preset")) && pm.indexOf ("My Norrsken Preset") < 0);
    }

    // --- A/B -------------------------------------------------------------------------------
    {
        pm.loadPreset (pm.indexOf ("Northern Lights"));
        p.selectAB (1);
        setValue (p, "glow", 90.0f);
        p.selectAB (0);
        const bool aBack = std::abs (value (p, "glow") - 55.0f) < 1e-3f;
        p.selectAB (1);
        check ("A/B keeps two independent settings", aBack && std::abs (value (p, "glow") - 90.0f) < 1e-3f);
        p.selectAB (0);
    }

    // --- Randomize, locks, undo ----------------------------------------------------------------
    {
        pm.loadPreset (pm.indexOf ("Northern Lights"));
        p.setRandomProfile (reverb::findProfile ("warm"));
        p.setRandomIntensity (1.0f);
        flushTimers();
        p.getUndoManager().beginNewTransaction();
        p.getLocks().setLocked ("mix", true);
        p.randomize (1234);
        const float decay1 = value (p, "decay"), mode1 = value (p, "mode");
        check ("randomize (Warm) picks Bloom, Cloud, Chorale or Echo within the profile's decay range",
               (mode1 == 1.0f || mode1 == 2.0f || mode1 == 3.0f || mode1 == 5.0f) && decay1 >= 3.0f - 1e-3f && decay1 <= 9.0f + 1e-3f,
               juce::String (mode1) + " decay " + juce::String (decay1));
        check ("locked mix is untouched", std::abs (value (p, "mix") - 35.0f) < 1e-3f);
        check ("bypass, delta and freeze are never randomized", value (p, "bypass") == 0.0f && value (p, "delta") == 0.0f && value (p, "freeze") == 0.0f);
        flushTimers();
        p.getUndoManager().undo();
        flushTimers();
        check ("undo restores the values before randomize", value (p, "mode") == 0.0f && std::abs (value (p, "decay") - 6.0f) < 1e-3f);
        p.getLocks().setLocked ("mix", false);

        pm.loadPreset (pm.indexOf ("Northern Lights"));
        p.getLocks().setLocked ("mode", true);
        p.setRandomProfile (reverb::findProfile ("experimental"));
        bool kept = true;
        for (std::uint64_t s = 1; s <= 10; ++s) { p.randomize (s * 31); kept &= value (p, "mode") == 0.0f; }
        check ("mode lock keeps the mode", kept);
        p.getLocks().setLocked ("mode", false);

        bool allProfiles = true;
        for (const auto& prof : reverb::randomizationProfiles())
        {
            p.setRandomProfile (reverb::findProfile (prof.id));
            for (std::uint64_t s = 1; s <= 5; ++s) { p.randomize (s * 101); allProfiles &= processFinite (p, 2, 4, 512); }
        }
        check ("every profile's random settings process finitely", allProfiles);
        p.setRandomProfile (reverb::findProfile ("subtle"));
    }

    // --- State ---------------------------------------------------------------------------------
    {
        pm.loadPreset (pm.indexOf ("Echo Galaxy"));
        setValue (p, "lowCut", 150.0f);
        p.setAdvancedOpen (true);
        p.getLocks().setLocked ("mode", true);
        p.setAnimationOn (false);
        juce::MemoryBlock state;
        p.getStateInformation (state);
        auto q = std::make_unique<ReverbAudioProcessor> (presetDir);
        q->setStateInformation (state.getData(), (int) state.getSize());
        bool same = true;
        for (auto* id : { "mode", "decay", "size", "glow", "air", "mix", "preDelay", "lowCut", "duck", "output" })
            same &= std::abs (value (p, id) - value (*q, id)) < 1e-4f;
        check ("state restores all parameters", same);
        check ("state restores preset name, modified mark, lock, advanced view and Animation off",
               q->getPresets().getCurrentName() == "Echo Galaxy" && q->getPresets().isModified() && q->getLocks().isLocked ("mode") && q->isAdvancedOpen()
               && ! q->isAnimationOn());
        p.setAnimationOn (true);
        p.getLocks().setLocked ("mode", false);
        p.setAdvancedOpen (false);
    }

    // --- Editor ------------------------------------------------------------------------------
    {
        pm.loadPreset (pm.indexOf ("Northern Lights"));
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        auto* pe = dynamic_cast<ReverbPluginEditor*> (editor.get());
        auto& ex = pe->getReverbEditor();
        check ("editor opens at 1200 x 600 or the saved size", pe != nullptr && editor->getWidth() >= 840);
        {
            auto& header = pe->getHeader();
            const auto em = header.getEmblemBounds(), preset = header.getPresetBounds();
            check ("header shows the Norrsken emblem between the logo and the preset name",
                   header.hasEmblem() && em.getX() > 100 && em.getRight() < preset.getX() && em.getHeight() == 36);
        }

        auto& column = ex.getModeColumn();
        const char* names[] { "SHIMMER", "BLOOM", "CLOUD", "CHORALE", "SWELL", "ECHO" };
        bool titles = column.getNumModes() == 6;
        for (int i = 0; i < 6 && titles; ++i) titles &= column.getKey (i).getTitle() == names[i];
        check ("mode column has one key per mode, named", titles);
        check ("mode column follows the mode", column.getSelectedIndex() == 0);
        column.getKey (4).onClick();
        check ("mode column key picks the mode", value (p, "mode") == 4.0f && column.getSelectedIndex() == 4);
        check ("the FREEZE switch sits under the picture, above the keys",
               ex.getFreezeSwitch().isVisible() && ex.getFreezeSwitch().getY() > column.getY() + (int) column.getPictureArea().getBottom() - 10
               && ex.getFreezeSwitch().getBottom() <= column.getY() + column.getKey (0).getY() + 4);
        ex.getFreezeSwitch().toggle();
        check ("the FREEZE switch freezes", value (p, "freeze") == 1.0f && ex.getKnob ("decay").getValueText() == "Frozen");
        ex.getFreezeSwitch().toggle();

        // Aurora names what it does in the current mode
        setValue (p, "glow", 40.0f);
        setValue (p, "mode", 0.0f);
        const auto shimmerText = ex.getKnob ("glow").getValueText();
        setValue (p, "mode", 3.0f);
        const auto choirText = ex.getKnob ("glow").getValueText();
        setValue (p, "mode", 1.0f);
        const auto bloomText = ex.getKnob ("glow").getValueText();
        check ("Aurora names its job per mode", shimmerText == "Glitter 40%" && choirText == "Choir 40%" && bloomText.startsWith ("Opens "),
               shimmerText + " / " + choirText + " / " + bloomText);
        setValue (p, "air", -30.0f);
        const auto warm = ex.getKnob ("air").getValueText();
        setValue (p, "air", 0.0f);
        check ("Air names its sides", warm == "Warm 30%" && ex.getKnob ("air").getValueText() == "Even", warm);
        setValue (p, "decay", 12.0f);
        check ("Decay reads in seconds", ex.getKnob ("decay").getValueText() == "12 s", ex.getKnob ("decay").getValueText());

        // The display follows the DSP: the low end rings longer than the top at Air 0,
        // the top as long at Air 100; Bloom starts quiet
        auto& viz = ex.getVisualizer();
        // (a mode change reaches the display after the previous change has rung out, 50 ms)
        setValue (p, "mode", 0.0f);
        setValue (p, "decay", 4.0f);
        setValue (p, "preDelay", 0.0f);
        processFinite (p, 2, 12, 512);
        viz.advance (0.05);
        const bool even = viz.envelopeDb (2.0f, 1) < viz.envelopeDb (2.0f, 0) - 6.0f;
        setValue (p, "air", 100.0f);
        processFinite (p, 2, 4, 512);
        viz.advance (0.05);
        const bool airy = viz.envelopeDb (2.0f, 1) > viz.envelopeDb (2.0f, 0) + 6.0f;
        setValue (p, "mode", 1.0f);
        setValue (p, "glow", 80.0f);
        processFinite (p, 2, 12, 512);
        viz.advance (0.05);
        const bool blooms = viz.envelopeDb (0.1f, 0) < viz.envelopeDb (1.5f, 0) - 6.0f && viz.getRightLegend().startsWith ("BLOOM");
        check ("display: the top dies first at Air 0, rings longest at Air 100; Bloom rises", even && airy && blooms,
               "Bloom " + juce::String (viz.envelopeDb (0.1f, 0), 1) + " dB at 0.1 s, " + juce::String (viz.envelopeDb (1.5f, 0), 1) + " dB at 1.5 s");

        ex.getKnob ("glow").resetToDefault();
        check ("double-click reset sets the default", std::abs (value (p, "glow") - 50.0f) < 0.05f);

        ex.setAdvancedOpen (true);
        check ("advanced opens Pre-delay, Low Cut and Duck", ex.getKnob ("preDelay").isVisible() && ex.getKnob ("duck").isVisible());
        ex.setAdvancedOpen (false);

        // --- The sky: Aurora turns the whole window from day to night -----------------------
        {
            using namespace lrc::ui;
            auto& sky = pe->getSky();
            const auto paintOnce = [&] { (void) editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f); };
            const auto day = theme::dayPalette();
            check ("the knob is called Aurora", p.getState().getParameter ("glow")->getName (32) == "Aurora");

            setValue (p, "glow", 0.0f);
            pe->updateSky (0.0, true);
            paintOnce();
            check ("Aurora 0: the window paints in daylight", sky.getNight() == 0.0f && theme::background == day.background
                   && theme::textPrimary == day.textPrimary && theme::espresso == day.espresso && sky.curtainStrength() < 0.01f);

            setValue (p, "glow", 100.0f);
            pe->updateSky (0.1);
            const float early = sky.getNight();
            for (int i = 0; i < 12; ++i) pe->updateSky (0.1);
            paintOnce();
            check ("Aurora up: night falls over about a second, not at once", early > 0.0f && early < 0.3f && sky.getNight() == 1.0f,
                   juce::String (early, 2) + " after 0.1 s");
            check ("Aurora 100: night, light text, the curtains up", theme::textPrimary.getPerceivedBrightness() > 0.8f
                   && theme::background.getAlpha() == 0 && sky.curtainStrength() > 0.9f, juce::String (sky.curtainStrength(), 2));

            setValue (p, "glow", 50.0f);
            pe->updateSky (0.0, true);
            const bool keepsNight = sky.isNightTarget();
            setValue (p, "glow", 45.0f);
            pe->updateSky (0.0, true);
            const bool toDay = ! sky.isNightTarget();
            setValue (p, "glow", 50.0f);
            pe->updateSky (0.0, true);
            check ("a knob resting at the border keeps the light it came from", keepsNight && toDay && ! sky.isNightTarget());

            // Readable at every Aurora, coming from day and from night: text on the sky, on
            // cards and keys, and ivory on knobs and selected keys
            float worst = 99.0f;
            juce::String where;
            for (int pass = 0; pass < 2; ++pass)
                for (int k = 0; k <= 20; ++k)
                {
                    const float a = (float) (pass == 0 ? k : 20 - k) * 5.0f;
                    setValue (p, "glow", a);
                    pe->updateSky (0.0, true);
                    const auto pal = sky.palette();
                    const auto skyC = sky.skyColour();
                    const auto over = [&skyC] (juce::Colour c) { return skyC.overlaidWith (c); };
                    const float cs[] = { theme::contrast (pal.textPrimary, skyC), theme::contrast (pal.textSecondary, skyC),
                                         theme::contrast (pal.textPrimary, over (pal.surface)), theme::contrast (pal.textSecondary, over (pal.surface)),
                                         theme::contrast (pal.textSecondary, pal.surfaceRaised), theme::contrast (pal.textOnDark, pal.espresso),
                                         theme::contrast (pal.textOnDark, over (pal.display)), theme::contrast (pal.textOnDarkDim, over (pal.footer)) };
                    for (float c : cs) if (c < worst) { worst = c; where = "Aurora " + juce::String ((int) a); }
                }
            check ("text stays readable at every Aurora (contrast 4.5:1 or more)", worst >= 4.5f, juce::String (worst, 1) + ":1 at " + where);

            // The brightest the curtains get behind the header's text
            setValue (p, "glow", 100.0f);
            pe->updateSky (0.0, true);
            {
                juce::Image backdrop (juce::Image::RGB, 1200, 64, true);
                {
                    juce::Graphics g (backdrop);   // (drawn when the Graphics ends)
                    sky.paint (g, { 0.0f, 0.0f, 1200.0f, 600.0f }, false);   // the curtains, not the stars
                }
                float lightest = 0.0f;
                juce::Colour brightest;
                for (int y = 0; y < 64; ++y)
                    for (int x = 0; x < 1200; ++x)
                    {
                        const auto c = backdrop.getPixelAt (x, y);
                        if (c.getPerceivedBrightness() > lightest) { lightest = c.getPerceivedBrightness(); brightest = c; }
                    }
                check ("the header's text stays readable over the brightest curtain", theme::contrast (sky.palette().textPrimary, brightest) >= 3.5f,
                       juce::String (theme::contrast (sky.palette().textPrimary, brightest), 1) + ":1");
            }

            // Motion: the curtains drift faster while the tail sounds, almost stand when
            // frozen, and stand still with Animation off (the day/night change is then at once)
            {
                lrc::reverb::ReverbSky quiet, loud, frozen;
                for (auto* s : { &quiet, &loud, &frozen }) s->setAurora (1.0f);
                for (int i = 0; i < 20; ++i)
                {
                    quiet.advance (0.1, 0.0f, false, true);
                    loud.advance (0.1, 1.0f, false, true);
                    frozen.advance (0.1, 1.0f, true, true);
                }
                check ("the curtains drift faster while the tail sounds, almost stand when frozen",
                       loud.getTime() > 2.0 * quiet.getTime() && frozen.getTime() < 0.5 * quiet.getTime(),
                       juce::String (quiet.getTime(), 2) + " / " + juce::String (loud.getTime(), 2) + " / " + juce::String (frozen.getTime(), 2));
                p.setAnimationOn (false);
                const double t0 = sky.getTime();
                setValue (p, "glow", 0.0f);
                pe->updateSky (1.0);
                check ("Animation off: the sky stands still, the light changes at once", sky.getTime() == t0 && sky.getNight() == 0.0f);
                p.setAnimationOn (true);
            }

            // What the moving sky adds to a frame of the window (message thread): the same
            // window painted in daylight without curtains, and at night with them moving
            {
                const auto frameMs = [&] (float aurora, bool motion)
                {
                    setValue (p, "glow", aurora);
                    p.setAnimationOn (motion);
                    pe->updateSky (0.0, true);
                    const double start = juce::Time::getMillisecondCounterHiRes();
                    for (int i = 0; i < 20; ++i)
                    {
                        pe->updateSky (1.0 / 20.0);
                        (void) editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
                    }
                    return (juce::Time::getMillisecondCounterHiRes() - start) / 20.0;
                };
                const double plain = frameMs (0.0f, false), night = frameMs (100.0f, true);
                p.setAnimationOn (true);
                check ("the night sky adds under 5 ms to a frame of the window", night - plain < 5.0,
                       juce::String (night - plain, 1) + " ms (" + juce::String (plain, 1) + " ms without)");
            }
        }

        editor->setSize (1500, 750);
        check ("editor resizes proportionally", editor->getWidth() == 1500 && p.getEditorSize().x == 1500);
        editor.reset();
        check ("a closed window leaves the daylight palette behind", lrc::ui::theme::background == lrc::ui::theme::dayPalette().background);
    }

    presetDir.deleteRecursively();
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
