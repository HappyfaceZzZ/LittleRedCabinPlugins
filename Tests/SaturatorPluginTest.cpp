// Plugin-level tests for the Saturator (Brasa): parameters, latency, presets, A/B,
// randomize + undo, locks, state, buses and the editor (mode column, knobs, display).
// Usage: SaturatorPluginTest

#include "Plugins/Saturator/PluginProcessor.h"
#include "Plugins/Saturator/PluginEditor.h"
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

    float value (SaturatorAudioProcessor& p, const char* id)
    {
        auto* prm = p.getState().getParameter (id);
        return prm->convertFrom0to1 (prm->getValue());
    }
    void setValue (SaturatorAudioProcessor& p, const char* id, float v)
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

    bool processFinite (SaturatorAudioProcessor& p, int channels, int blocks, int size)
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
    const auto presetDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("LRCSaturatorTestPresets");
    presetDir.deleteRecursively();

    auto proc = std::make_unique<SaturatorAudioProcessor> (presetDir);
    auto& p = *proc;
    p.prepareToPlay (48000.0, 512);
    const int latency = dsp::Oversampler4x::latency;

    // --- Parameters --------------------------------------------------------------------
    {
        const juce::StringArray expected { "type", "drive", "tone", "dynamics", "mix", "lowCut", "highCut", "bias",
                                           "output", "bandOn", "bandLow", "bandHigh", "bandSolo", "autoGain", "bypass", "delta" };
        juce::StringArray ids;
        for (auto* prm : p.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm)) ids.add (r->getParameterID());
        check ("parameter ids are the stable set, in order", ids == expected, ids.joinIntoString (","));
        check ("defaults: Tube, drive 35, tone 0, dynamics 0, mix 100, cuts off, bias 0",
               value (p, "type") == 1.0f && std::abs (value (p, "drive") - 35.0f) < 1e-3f && value (p, "tone") == 0.0f
               && value (p, "dynamics") == 0.0f && std::abs (value (p, "mix") - 100.0f) < 1e-3f
               && std::abs (value (p, "lowCut") - 20.0f) < 1e-2f && std::abs (value (p, "highCut") - 20000.0f) < 1.0f && value (p, "bias") == 0.0f);
        check ("type names as the host sees them", p.getState().getParameter ("type")->getCurrentValueAsText() == "Tube"
               && p.getState().getParameter ("type")->getText (1.0f, 32) == "Saw");
        check ("bypass parameter is reported to the host", p.getBypassParameter() == p.getState().getParameter ("bypass"));
        check ("latency reported to the host, no tail", p.getLatencySamples() == latency && p.getTailLengthSeconds() == 0.0,
               juce::String (p.getLatencySamples()));
    }

    // --- Buses ---------------------------------------------------------------------------
    {
        juce::AudioProcessor::BusesLayout monoStereo;
        monoStereo.inputBuses.add (juce::AudioChannelSet::mono()); monoStereo.outputBuses.add (juce::AudioChannelSet::stereo());
        auto m = std::make_unique<SaturatorAudioProcessor> (presetDir);
        m->setBusesLayout (monoStereo);
        m->prepareToPlay (44100.0, 256);
        juce::AudioBuffer<float> b (2, 256);
        juce::MidiBuffer midi;
        bool ok = true;
        for (int k = 0; k < 100; ++k)
        {
            b.clear();
            for (int i = 0; i < 256; ++i) b.setSample (0, i, std::sin ((k * 256 + i) * 0.03f) * 0.5f);
            m->processBlock (b, midi);
            for (int i = 0; i < 256; ++i) ok &= std::isfinite (b.getSample (1, i));
        }
        check ("mono in / stereo out: both channels get the sound", ok && b.getRMSLevel (1, 0, 256) > 0.1f);
        check ("stereo processing stays finite", processFinite (p, 2, 100, 512));
    }

    // --- Mix 0% is the input, delayed by the reported latency, bit for bit ----------------------
    {
        auto q = std::make_unique<SaturatorAudioProcessor> (presetDir);
        juce::Random rnd (11);
        for (auto* prm : q->getParameters()) prm->setValueNotifyingHost (rnd.nextFloat());
        for (auto* id : { "mix", "bandOn", "bypass", "delta" }) q->getState().getParameter (id)->setValueNotifyingHost (0.0f);
        q->getState().getParameter ("output")->setValueNotifyingHost (0.5f);   // 0 dB
        q->prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> b (2, 512);
        juce::MidiBuffer midi;
        std::vector<float> in, out;
        for (int block = 0; block < 40; ++block)
        {
            for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < 512; ++k) b.setSample (ch, k, (float) std::sin ((block * 512 + k) * 0.05 + ch) * 0.3f);
            for (int k = 0; k < 512; ++k) in.push_back (b.getSample (0, k));
            q->processBlock (b, midi);
            for (int k = 0; k < 512; ++k) out.push_back (b.getSample (0, k));
        }
        float maxDiff = 0.0f;
        for (size_t k = 10000; k < out.size(); ++k) maxDiff = juce::jmax (maxDiff, std::abs (out[k] - in[k - (size_t) latency]));
        check ("mix 0% with random other settings: the input delayed by the latency, bit-exact", maxDiff == 0.0f, juce::String (maxDiff));
    }

    // --- Presets -------------------------------------------------------------------------
    auto& pm = p.getPresets();
    {
        check ("at least 15 factory presets", pm.getNumPresets() >= 15, juce::String (pm.getNumPresets()));
        const int idx = pm.indexOf ("Vocal Velvet");
        pm.loadPreset (idx);
        check ("loading a factory preset sets its values",
               value (p, "type") == 1.0f && std::abs (value (p, "drive") - 45.0f) < 1e-3f && std::abs (value (p, "dynamics") - 50.0f) < 1e-3f
               && std::abs (value (p, "lowCut") - 90.0f) < 0.05f && ! pm.isModified());
        check ("missing values in a preset fall back to defaults", value (p, "bias") == 0.0f);
        setValue (p, "drive", 20.0f);
        check ("changing a value marks the preset modified", pm.isModified());
        setValue (p, "drive", 45.0f);
        check ("changing it back clears the modified mark", ! pm.isModified());

        setValue (p, "tone", 33.0f);
        juce::String error;
        const bool saved = pm.saveUserPreset ("My Brasa Preset", &error);
        const auto file = presetDir.getChildFile ("My Brasa Preset.lrcpreset");
        check ("save user preset writes a file", saved && file.existsAsFile(), error);
        setValue (p, "tone", -10.0f);
        pm.loadPreset (pm.indexOf ("My Brasa Preset"));
        check ("user preset recalls its values", std::abs (value (p, "tone") - 33.0f) < 0.01f);
        const auto xml = file.loadFileAsString();
        check ("preset file is versioned XML for lrc.saturator", xml.contains ("effect=\"lrc.saturator\"") && xml.contains ("effectVersion=\"1\""));
        check ("preset files never store bypass or delta", ! xml.contains ("id=\"bypass\"") && ! xml.contains ("id=\"delta\""));
        check ("presets of other effects are rejected",
               ! pm.fromXmlString ("<LittleRedCabinPreset format=\"1\" effect=\"lrc.delay\" name=\"X\"/>").has_value());
        check ("delete user preset", pm.deleteUserPreset (pm.indexOf ("My Brasa Preset")) && pm.indexOf ("My Brasa Preset") < 0);
    }

    // --- A/B -------------------------------------------------------------------------------
    {
        pm.loadPreset (pm.indexOf ("Warm Glow"));
        p.selectAB (1);
        setValue (p, "drive", 80.0f);
        p.selectAB (0);
        const bool aBack = std::abs (value (p, "drive") - 30.0f) < 1e-3f;
        p.selectAB (1);
        check ("A/B keeps two independent settings", aBack && std::abs (value (p, "drive") - 80.0f) < 1e-3f);
        p.selectAB (0);
    }

    // --- Randomize, locks, undo ----------------------------------------------------------------
    {
        pm.loadPreset (pm.indexOf ("Warm Glow"));
        p.setRandomProfile (saturator::findProfile ("warm"));
        p.setRandomIntensity (1.0f);
        flushTimers();
        p.getUndoManager().beginNewTransaction();
        p.getLocks().setLocked ("mix", true);
        p.randomize (1234);
        const float drive1 = value (p, "drive"), type1 = value (p, "type");
        check ("randomize (Warm) picks Tube, Tape or Iron within the profile's drive range",
               (type1 == 0.0f || type1 == 1.0f || type1 == 2.0f) && drive1 >= 30.0f - 1e-3f && drive1 <= 65.0f + 1e-3f,
               juce::String (type1) + " drive " + juce::String (drive1));
        check ("locked mix is untouched", std::abs (value (p, "mix") - 100.0f) < 1e-3f);
        check ("bypass and delta are never randomized", value (p, "bypass") == 0.0f && value (p, "delta") == 0.0f);
        flushTimers();
        p.getUndoManager().undo();
        flushTimers();
        check ("undo restores the values before randomize", value (p, "type") == 1.0f && std::abs (value (p, "drive") - 30.0f) < 1e-3f);
        p.getLocks().setLocked ("mix", false);

        pm.loadPreset (pm.indexOf ("Warm Glow"));
        p.getLocks().setLocked ("type", true);
        p.setRandomProfile (saturator::findProfile ("experimental"));
        bool kept = true;
        for (std::uint64_t s = 1; s <= 10; ++s) { p.randomize (s * 31); kept &= value (p, "type") == 1.0f; }
        check ("type lock keeps the type", kept);
        p.getLocks().setLocked ("type", false);

        bool allProfiles = true;
        for (const auto& prof : saturator::randomizationProfiles())
        {
            p.setRandomProfile (saturator::findProfile (prof.id));
            for (std::uint64_t s = 1; s <= 5; ++s) { p.randomize (s * 101); allProfiles &= processFinite (p, 2, 4, 512); }
        }
        check ("every profile's random settings process finitely", allProfiles);
        p.setRandomProfile (saturator::findProfile ("subtle"));
    }

    // --- State ---------------------------------------------------------------------------------
    {
        pm.loadPreset (pm.indexOf ("Amp Edge"));
        setValue (p, "highCut", 9000.0f);
        p.setAdvancedOpen (true);
        p.getLocks().setLocked ("type", true);
        juce::MemoryBlock state;
        p.getStateInformation (state);
        auto q = std::make_unique<SaturatorAudioProcessor> (presetDir);
        q->setStateInformation (state.getData(), (int) state.getSize());
        bool same = true;
        for (auto* id : { "type", "drive", "tone", "dynamics", "mix", "lowCut", "highCut", "bias", "output" })
            same &= std::abs (value (p, id) - value (*q, id)) < 1e-4f;
        check ("state restores all parameters", same);
        check ("state restores preset name, modified mark, lock and advanced view",
               q->getPresets().getCurrentName() == "Amp Edge" && q->getPresets().isModified() && q->getLocks().isLocked ("type") && q->isAdvancedOpen());
        p.getLocks().setLocked ("type", false);
        p.setAdvancedOpen (false);
    }

    // --- Editor ------------------------------------------------------------------------------
    {
        pm.loadPreset (pm.indexOf ("Warm Glow"));
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        auto* pe = dynamic_cast<SaturatorPluginEditor*> (editor.get());
        auto& ex = pe->getSaturatorEditor();
        check ("editor opens at 1200 x 600 or the saved size", pe != nullptr && editor->getWidth() >= 840);
        {
            auto& header = pe->getHeader();
            const auto em = header.getEmblemBounds(), preset = header.getPresetBounds();
            check ("header shows the Brasa emblem between the logo and the preset name",
                   header.hasEmblem() && em.getX() > 100 && em.getRight() < preset.getX() && em.getHeight() == 36);
        }

        auto& column = ex.getModeColumn();
        const char* names[] { "TAPE", "TUBE", "IRON", "CLIP", "PHONE", "SAW" };
        bool titles = column.getNumModes() == 6;
        for (int i = 0; i < 6 && titles; ++i) titles &= column.getKey (i).getTitle() == names[i];
        check ("mode column has one key per type, named", titles);
        check ("mode column follows the type", column.getSelectedIndex() == 1);
        column.getKey (5).onClick();
        check ("mode column key picks the type", value (p, "type") == 5.0f && column.getSelectedIndex() == 5);
        check ("six keys sit in two rows of three", column.getKey (0).getY() == column.getKey (2).getY()
                                                   && column.getKey (3).getY() > column.getKey (0).getBottom()
                                                   && column.getKey (3).getX() == column.getKey (0).getX());
        check ("the picture still has room above the keys", column.getPictureArea().getBottom() < (float) column.getKey (0).getY() - 60.0f
                                                           && column.getPictureArea().getWidth() >= 140.0f,
               juce::String (column.getPictureArea().getWidth()));

        setValue (p, "tone", -30.0f);
        setValue (p, "dynamics", 40.0f);
        check ("Tone and Dynamics name their sides", ex.getKnob ("tone").getValueText() == "Dark 30%" && ex.getKnob ("dynamics").getValueText() == "Punch 40%",
               ex.getKnob ("tone").getValueText() + " / " + ex.getKnob ("dynamics").getValueText());
        setValue (p, "tone", 0.0f);
        setValue (p, "dynamics", -25.0f);
        check ("... Flat and Squash", ex.getKnob ("tone").getValueText() == "Flat" && ex.getKnob ("dynamics").getValueText() == "Squash 25%");
        check ("the cuts read Off at their ends", ex.getKnob ("lowCut").getValueText() == "Off" && ex.getKnob ("highCut").getValueText() == "Off");
        setValue (p, "lowCut", 120.0f);
        check ("... and their frequency otherwise", ex.getKnob ("lowCut").getValueText() == "120 Hz", ex.getKnob ("lowCut").getValueText());

        // The display analyses the curve the DSP runs: Tube even (the 2nd leads at moderate
        // drive; pushed harder the odd ones take over, as in a real tube stage), Clip odd
        auto& viz = ex.getVisualizer();
        setValue (p, "type", 1.0f);
        setValue (p, "drive", 35.0f);
        processFinite (p, 2, 4, 512);
        viz.advance (0.05);
        const bool tubeEven = viz.getHarmonicDb (2) > viz.getHarmonicDb (3) && viz.getThdPercent() > 1.0f;
        const juce::String tubeText = juce::String (viz.getHarmonicDb (2), 1) + " / " + juce::String (viz.getHarmonicDb (3), 1);
        setValue (p, "type", 3.0f);
        setValue (p, "drive", 60.0f);
        processFinite (p, 2, 4, 512);
        viz.advance (0.05);
        const bool clipOdd = viz.getHarmonicDb (2) <= -59.0f && viz.getHarmonicDb (3) > -40.0f;
        check ("display: Tube's 2nd harmonic leads at moderate drive, Clip only odd ones", tubeEven && clipOdd,
               tubeText + "; " + juce::String (viz.getHarmonicDb (2)) + " / " + juce::String (viz.getHarmonicDb (3)));

        ex.getKnob ("drive").resetToDefault();
        check ("double-click reset sets the default", std::abs (value (p, "drive") - 35.0f) < 0.05f);

        ex.setAdvancedOpen (true);
        check ("advanced opens Low Cut, High Cut and Bias", ex.getKnob ("bias").isVisible() && ex.getKnob ("lowCut").isVisible());
        ex.setAdvancedOpen (false);

        editor->setSize (1500, 750);
        check ("editor resizes proportionally", editor->getWidth() == 1500 && p.getEditorSize().x == 1500);
        editor.reset();
    }

    presetDir.deleteRecursively();
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
