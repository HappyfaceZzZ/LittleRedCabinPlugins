// Plugin-level tests: parameters, presets, A/B, randomize + undo, locks, state,
// buses, and the expanded + compact editors sharing one parameter state.
// Usage: ChorusPluginTest

#include "Plugins/Chorus/PluginProcessor.h"
#include "Plugins/Chorus/PluginEditor.h"
#include "Effects/Chorus/ChorusCompactEditor.h"
#include <cstdio>

using namespace lrc;

namespace
{
    int failures = 0, checks = 0;
    void check (const juce::String& name, bool ok, const juce::String& detail = {})
    {
        ++checks;
        std::printf ("%-66s %s %s\n", name.toRawUTF8(), ok ? "OK" : "FAIL", detail.toRawUTF8());
        if (! ok) ++failures;
    }

    float value (ChorusAudioProcessor& p, const char* id)
    {
        auto* prm = p.getState().getParameter (id);
        return prm->convertFrom0to1 (prm->getValue());
    }
    void setValue (ChorusAudioProcessor& p, const char* id, float v)
    {
        auto* prm = p.getState().getParameter (id);
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    }
    // APVTS writes parameter changes into its (undoable) tree on a timer.
    void flushTimers()
    {
        juce::Thread::sleep (60);
        juce::Timer::callPendingTimersSynchronously();
    }

    bool processFinite (ChorusAudioProcessor& p, int channels, int blocks, int size)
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
    const auto presetDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("LRCChorusTestPresets");
    presetDir.deleteRecursively();

    auto proc = std::make_unique<ChorusAudioProcessor> (presetDir);
    auto& p = *proc;
    p.prepareToPlay (48000.0, 512);

    // --- Parameters --------------------------------------------------------------------
    {
        const juce::StringArray expected { "algorithm", "rate", "depth", "delay", "feedback", "spread", "mix", "lowCut",
                                           "highCut", "drift", "phase", "color", "sync", "division", "output",
                                           "bandOn", "bandLow", "bandHigh", "bandSolo", "autoGain", "bypass",
                                           "delta", "dim1", "dim2", "dim3", "dim4" };   // appended after the first release
        juce::StringArray ids;
        for (auto* prm : p.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm)) ids.add (r->getParameterID());
        check ("parameter ids are the stable set, in order", ids == expected, ids.joinIntoString (","));
        check ("defaults: rate 0.78 Hz, depth 42, delay 14, feedback 12, spread 85, mix 35",
               std::abs (value (p, "rate") - 0.78f) < 1e-4f && std::abs (value (p, "depth") - 42.0f) < 1e-3f
               && std::abs (value (p, "delay") - 14.0f) < 1e-3f && std::abs (value (p, "feedback") - 12.0f) < 1e-3f
               && std::abs (value (p, "spread") - 85.0f) < 1e-3f && std::abs (value (p, "mix") - 35.0f) < 1e-3f,
               juce::String (value (p, "delay"), 6));
        check ("bypass parameter is reported to the host", p.getBypassParameter() == p.getState().getParameter ("bypass"));
        auto* rate = p.getState().getParameter ("rate");
        check ("rate text: 0.78 Hz and parses typed values",
               rate->getText (rate->getValue(), 32) == "0.78 Hz" && std::abs (rate->convertFrom0to1 (rate->getValueForText ("2.5")) - 2.5f) < 1e-3f);
        check ("rate knob is logarithmic (1 Hz near the middle)", std::abs (rate->convertTo0to1 (0.632f) - 0.5f) < 0.01f);
        check ("latency 0, tail reported", p.getLatencySamples() == 0 && p.getTailLengthSeconds() > 0.0);
    }

    // --- Buses ---------------------------------------------------------------------------
    {
        juce::AudioProcessor::BusesLayout mono, monoStereo, stereoMono;
        mono.inputBuses.add (juce::AudioChannelSet::mono()); mono.outputBuses.add (juce::AudioChannelSet::mono());
        monoStereo.inputBuses.add (juce::AudioChannelSet::mono()); monoStereo.outputBuses.add (juce::AudioChannelSet::stereo());
        stereoMono.inputBuses.add (juce::AudioChannelSet::stereo()); stereoMono.outputBuses.add (juce::AudioChannelSet::mono());
        check ("layouts: mono, mono->stereo, stereo supported; stereo->mono not",
               p.checkBusesLayoutSupported (mono) && p.checkBusesLayoutSupported (monoStereo) && ! p.checkBusesLayoutSupported (stereoMono));

        auto m = std::make_unique<ChorusAudioProcessor> (presetDir);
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
        check ("mono in / stereo out: right channel gets the chorus", ok && b.getRMSLevel (1, 0, 256) > 0.1f);
        check ("stereo processing stays finite", processFinite (p, 2, 100, 512));
    }

    // --- Mix 0% with unusual other settings is bit-exact (same values as a host fuzz) ------
    {
        auto q = std::make_unique<ChorusAudioProcessor> (presetDir);
        const float norm[] = { 0.566389740f, 0.304337561f, 0.186889395f, 0.405473351f, 0.037620112f, 0.466696680f, 0.0f,
                               0.165204555f, 0.272525311f, 0.999951363f, 0.231195450f, 0.039084405f, 0.851388812f, 0.020837462f, 0.5f,
                               0.0f, 0.3f, 0.7f, 1.0f, 1.0f, 0.0f };   // band off (solo set, ignored), auto gain on
        int i = 0;
        for (auto* prm : q->getParameters()) prm->setValueNotifyingHost (norm[i++]);
        q->prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> in (2, 512), out (2, 512);
        juce::MidiBuffer midi;
        float maxDiff = 0.0f;
        for (int block = 0; block < 60; ++block)
        {
            for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < 512; ++k) in.setSample (ch, k, (float) std::sin ((block * 512 + k) * 0.05 + ch) * 0.3f);
            out.makeCopyOf (in);
            q->processBlock (out, midi);
            if (block >= 20)
                for (int ch = 0; ch < 2; ++ch) for (int k = 0; k < 512; ++k) maxDiff = juce::jmax (maxDiff, std::abs (out.getSample (ch, k) - in.getSample (ch, k)));
        }
        check ("mix 0% with extreme other settings is bit-exact", maxDiff == 0.0f, juce::String (maxDiff));
    }

    // --- Presets -------------------------------------------------------------------------
    auto& pm = p.getPresets();
    {
        check ("at least 15 factory presets", pm.getNumPresets() >= 15, juce::String (pm.getNumPresets()));
        const int idx = pm.indexOf ("Velvet Strings");
        pm.loadPreset (idx);
        check ("loading a factory preset sets its values", value (p, "algorithm") == 1.0f && value (p, "depth") == 58.0f && ! pm.isModified());
        check ("missing values in a preset fall back to defaults", value (p, "color") == 20.0f && value (p, "output") == 0.0f);
        setValue (p, "depth", 30.0f);
        check ("changing a value marks the preset modified", pm.isModified());
        setValue (p, "depth", 58.0f);
        check ("changing it back clears the modified mark", ! pm.isModified());

        pm.loadNext();
        check ("next preset", pm.getCurrentIndex() == idx + 1);
        pm.loadPrevious(); pm.loadPrevious();
        check ("previous preset", pm.getCurrentIndex() == idx - 1);
        pm.loadPreset (0); pm.loadPrevious();
        check ("navigation wraps around", pm.getCurrentIndex() == pm.getNumPresets() - 1);

        setValue (p, "rate", 2.0f);
        juce::String error;
        const bool saved = pm.saveUserPreset ("My Test Preset", &error);
        const auto file = presetDir.getChildFile ("My Test Preset.lrcpreset");
        check ("save user preset writes a file", saved && file.existsAsFile(), error);
        check ("saved preset appears in the list and is current", pm.indexOf ("My Test Preset") >= 0 && pm.getCurrentName() == "My Test Preset" && ! pm.isModified());
        check ("factory names cannot be overwritten", ! pm.saveUserPreset ("Soft Focus", &error));
        setValue (p, "rate", 0.3f);
        pm.loadPreset (pm.indexOf ("My Test Preset"));
        check ("user preset recalls its values", std::abs (value (p, "rate") - 2.0f) < 1e-3f);

        const auto xml = file.loadFileAsString();
        check ("preset file is versioned XML", xml.contains ("format=\"1\"") && xml.contains ("effect=\"lrc.chorus\"") && xml.contains ("effectVersion=\"1\""));
        auto future = pm.fromXmlString ("<LittleRedCabinPreset format=\"2\" effect=\"lrc.chorus\" effectVersion=\"5\" name=\"Future\">"
                                        "<Value id=\"depth\" value=\"77\"/><Value id=\"newThing\" value=\"3\"/></LittleRedCabinPreset>");
        check ("newer preset files load: unknown ids ignored, missing ids default",
               future.has_value() && future->values["depth"] == 77.0f && future->values.count ("newThing") == 0 && future->values["mix"] == 35.0f);
        check ("presets of other effects are rejected",
               ! pm.fromXmlString ("<LittleRedCabinPreset format=\"1\" effect=\"lrc.reverb\" name=\"X\"/>").has_value());
        check ("delete user preset", pm.deleteUserPreset (pm.indexOf ("My Test Preset")) && pm.indexOf ("My Test Preset") < 0);
    }

    // --- A/B -------------------------------------------------------------------------------
    {
        pm.loadPreset (pm.indexOf ("Soft Focus"));
        p.selectAB (1);
        setValue (p, "mix", 80.0f);
        p.selectAB (0);
        const bool aBack = value (p, "mix") == 35.0f;
        p.selectAB (1);
        check ("A/B keeps two independent settings", aBack && value (p, "mix") == 80.0f);
        p.selectAB (0);
    }

    // --- Randomize, locks, undo ----------------------------------------------------------------
    {
        pm.loadPreset (pm.indexOf ("Soft Focus"));
        p.setRandomProfile (chorus::findProfile ("lush"));
        p.setRandomIntensity (1.0f);
        flushTimers();
        p.getUndoManager().beginNewTransaction();

        p.getLocks().setLocked ("depth", true);
        p.randomize (1234);
        const float rate1 = value (p, "rate"), mix1 = value (p, "mix");
        check ("randomize (Lush) selects Ensemble and stays in the profile ranges",
               value (p, "algorithm") == 1.0f && value (p, "mix") >= 35.0f && value (p, "mix") <= 55.0f && value (p, "spread") >= 80.0f);
        check ("locked depth is untouched", value (p, "depth") == 42.0f);
        check ("bypass is never randomized", value (p, "bypass") == 0.0f);
        check ("randomize marks the preset modified", pm.isModified());

        flushTimers();
        p.getUndoManager().undo();
        flushTimers();
        check ("undo restores the values before randomize", value (p, "algorithm") == 0.0f && std::abs (value (p, "rate") - 0.78f) < 1e-3f && value (p, "mix") == 35.0f);
        p.getUndoManager().redo();
        flushTimers();
        check ("redo brings the randomized values back", std::abs (value (p, "rate") - rate1) < 1e-3f && std::abs (value (p, "mix") - mix1) < 1e-3f);

        pm.loadPreset (pm.indexOf ("Soft Focus"));
        p.randomize (1234);
        check ("same seed from the same start gives the same result", std::abs (value (p, "rate") - rate1) < 1e-4f && std::abs (value (p, "mix") - mix1) < 1e-4f);

        pm.loadPreset (pm.indexOf ("Soft Focus"));
        p.getLocks().setLocked ("algorithm", true);
        p.randomize (99);
        check ("algorithm lock keeps the mode", value (p, "algorithm") == 0.0f);
        p.getLocks().setLocked ("algorithm", false);

        pm.loadPreset (pm.indexOf ("Soft Focus"));
        p.getLocks().setModuleLocked (true);
        p.randomize (77);
        check ("module lock: randomize changes nothing", ! pm.isModified());
        p.getLocks().setModuleLocked (false);

        pm.loadPreset (pm.indexOf ("Soft Focus"));
        p.setRandomIntensity (0.0f);
        p.randomize (55);
        check ("intensity 0 keeps the current values", ! pm.isModified());
        p.setRandomIntensity (0.75f);
    }

    // --- State ---------------------------------------------------------------------------------
    {
        pm.loadPreset (pm.indexOf ("Dream Guitar"));
        setValue (p, "drift", 66.0f);
        p.setRandomProfile (chorus::findProfile ("vintage"));
        p.setAdvancedOpen (true);
        p.selectAB (1);
        setValue (p, "mix", 12.0f);
        juce::MemoryBlock state;
        p.getStateInformation (state);

        auto q = std::make_unique<ChorusAudioProcessor> (presetDir);
        q->setStateInformation (state.getData(), (int) state.getSize());
        bool same = true;
        for (auto* id : { "algorithm", "rate", "depth", "delay", "feedback", "spread", "mix", "drift", "highCut" })
            same &= std::abs (value (p, id) - value (*q, id)) < 1e-4f;
        check ("state restores all parameters", same);
        check ("state restores preset name and modified mark", q->getPresets().getCurrentName() == "Dream Guitar" && q->getPresets().isModified());
        check ("state restores locks, profile, advanced view and A/B slot",
               q->getLocks().isLocked ("depth") && q->getRandomProfile() == chorus::findProfile ("vintage")
               && q->isAdvancedOpen() && q->getAB().getActive() == 1);
        q->selectAB (0);
        check ("restored A slot holds the A settings", std::abs (value (*q, "drift") - 66.0f) < 1e-3f && value (*q, "mix") != 12.0f);
        q->setStateInformation ("garbage", 7);
        check ("garbage state is ignored", value (*q, "drift") == 66.0f);
        check ("state before processing works", [] { ChorusAudioProcessor fresh; juce::MemoryBlock m; fresh.getStateInformation (m); return m.getSize() > 0; }());
        p.selectAB (0);
    }

    // --- Focus band and auto gain -------------------------------------------------------
    {
        check ("auto gain is on by default, the band off", value (p, "autoGain") == 1.0f && value (p, "bandOn") == 0.0f);
        setValue (p, "autoGain", 0.0f);
        setValue (p, "bandSolo", 1.0f);
        setValue (p, "bandOn", 1.0f);
        setValue (p, "bandLow", 300.0f);
        pm.loadPreset (pm.indexOf ("Velvet Strings"));
        check ("presets keep the user's auto gain and band solo", value (p, "autoGain") == 0.0f && value (p, "bandSolo") == 1.0f);
        check ("presets set the band like any sound setting", value (p, "bandOn") == 0.0f && std::abs (value (p, "bandLow") - 200.0f) < 0.01f);

        setValue (p, "bandOn", 1.0f);
        setValue (p, "bandHigh", 3000.0f);
        p.setRandomIntensity (1.0f);
        p.randomize (4242);
        check ("randomize leaves the band and auto gain alone",
               value (p, "bandOn") == 1.0f && std::abs (value (p, "bandHigh") - 3000.0f) < 0.5f && value (p, "autoGain") == 0.0f);
        p.setRandomIntensity (0.75f);

        juce::MemoryBlock st;
        p.getStateInformation (st);
        auto q = std::make_unique<ChorusAudioProcessor> (presetDir);
        q->setStateInformation (st.getData(), (int) st.getSize());
        check ("state restores band, solo and auto gain",
               value (*q, "bandOn") == 1.0f && std::abs (value (*q, "bandHigh") - 3000.0f) < 0.5f
               && value (*q, "bandSolo") == 1.0f && value (*q, "autoGain") == 0.0f);

        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        auto* pe = dynamic_cast<ChorusPluginEditor*> (ed.get());
        auto& strip = pe->getChorusEditor().getBandStrip();
        strip.setBand (500.0f, 2500.0f);
        check ("band strip sets both edges as one gesture", std::abs (value (p, "bandLow") - 500.0f) < 0.5f && std::abs (value (p, "bandHigh") - 2500.0f) < 1.0f);
        check ("band strip maps 20 Hz - 20 kHz across its track",
               std::abs (strip.xForHz (20.0f) - strip.getTrackArea().getX()) < 0.5f
               && std::abs (strip.xForHz (20000.0f) - strip.getTrackArea().getRight()) < 0.5f
               && std::abs (strip.hzForX (strip.xForHz (1000.0f)) - 1000.0f) < 1.0f);
        ed.reset();

        setValue (p, "bandOn", 0.0f);
        setValue (p, "bandSolo", 0.0f);
        setValue (p, "autoGain", 1.0f);
    }

    // --- Delta: the output minus the input --------------------------------------------------------
    {
        // Two identical instances, one listening to the delta (auto gain off: it is not in the delta)
        auto makeOne = [&] (bool delta, float mix)
        {
            auto q = std::make_unique<ChorusAudioProcessor> (presetDir);
            setValue (*q, "autoGain", 0.0f);
            setValue (*q, "mix", mix);
            setValue (*q, "output", -3.0f);
            setValue (*q, "delta", delta ? 1.0f : 0.0f);
            q->prepareToPlay (48000.0, 256);
            return q;
        };
        auto normal = makeOne (false, 50.0f), delta = makeOne (true, 50.0f), silent = makeOne (true, 0.0f);
        juce::MidiBuffer midi;
        juce::Random rnd (11);
        float maxErr = 0.0f, maxDelta = 0.0f, maxSilent = 0.0f;
        for (int block = 0; block < 40; ++block)
        {
            juce::AudioBuffer<float> in (2, 256);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 256; ++i) in.setSample (c, i, 0.5f * (rnd.nextFloat() - 0.5f));
            juce::AudioBuffer<float> a (in), d (in), z (in);
            normal->processBlock (a, midi);
            delta->processBlock (d, midi);
            silent->processBlock (z, midi);
            const float out = juce::Decibels::decibelsToGain (-3.0f);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 256; ++i)
                {
                    // normal = pre * out, delta = (pre - in) * out
                    const float expected = a.getSample (c, i) - in.getSample (c, i) * out;
                    maxErr = std::max (maxErr, std::abs (d.getSample (c, i) - expected));
                    maxDelta = std::max (maxDelta, std::abs (d.getSample (c, i)));
                    maxSilent = std::max (maxSilent, std::abs (z.getSample (c, i)));
                }
        }
        check ("delta plays exactly the output minus the input", maxErr < 1.0e-5f && maxDelta > 0.01f,
               juce::String (maxErr) + " / " + juce::String (maxDelta));
        check ("delta at 0 % mix is silence", maxSilent < 1.0e-6f, juce::String (maxSilent));

        setValue (p, "delta", 1.0f);
        pm.loadPreset (pm.indexOf ("Soft Focus"));
        p.randomize (4242);
        check ("presets and randomize leave delta alone", value (p, "delta") == 1.0f);
        setValue (p, "delta", 0.0f);
    }

    // --- Editors: expanded and compact share one parameter state ---------------------------------
    {
        pm.loadPreset (pm.indexOf ("Soft Focus"));
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        auto* pe = dynamic_cast<ChorusPluginEditor*> (editor.get());
        chorus::ChorusCompactEditor compact (p.getUiContext(), p.getDsp().getVisualState());
        check ("editor opens at 1200 x 600 or the saved size", pe != nullptr && editor->getWidth() >= 840);

        compact.getDepthKnob().setNormalisedAsGesture (0.9f);
        const float d = value (p, "depth");
        check ("compact Depth knob changes the parameter", std::abs (d - 90.0f) < 0.01f);
        check ("expanded Depth knob follows immediately", std::abs (pe->getChorusEditor().getKnob ("depth").getPlainValue() - d) < 0.01f);
        pe->getChorusEditor().getKnob ("mix").setNormalisedAsGesture (0.6f);
        check ("compact Mix knob follows the expanded one", std::abs (compact.getMixKnob().getPlainValue() - 60.0f) < 0.01f);
        compact.cycleAlgorithm();
        check ("compact algorithm button cycles the mode", value (p, "algorithm") == 1.0f);
        {
            auto& ce = pe->getChorusEditor();
            auto& column = ce.getModeColumn();
            check ("mode column follows the algorithm", column.getSelectedIndex() == 1);
            ce.refreshStates();
            check ("Dimension buttons hidden outside Dimension", ! ce.getDimensionButtons().isVisible());
            column.getKey (2).onClick();
            ce.refreshStates();
            check ("mode column key picks the algorithm", value (p, "algorithm") == 2.0f && column.getSelectedIndex() == 2);
            check ("Dimension buttons show under the Dimension picture",
                   ce.getDimensionButtons().isVisible()
                   && column.getBounds().contains (ce.getDimensionButtons().getBounds())
                   && ce.getDimensionButtons().getY() > column.getY() + (int) column.getPictureArea().getBottom());
            column.getKey (1).onClick();
        }

        setValue (p, "algorithm", 2.0f);
        pe->getChorusEditor().refreshStates();
        check ("Dimension disables Drift and Phase", ! pe->getChorusEditor().getKnob ("drift").isEnabled() && ! pe->getChorusEditor().getKnob ("phase").isEnabled()
                                                     && pe->getChorusEditor().getKnob ("color").isEnabled());
        setValue (p, "sync", 1.0f);
        setValue (p, "division", 5.0f);
        pe->getChorusEditor().refreshStates();
        check ("sync shows the division on the Rate knob", pe->getChorusEditor().getKnob ("rate").getValueText() == "1/2"
                                                           && pe->getChorusEditor().getKnob ("division").isEnabled());
        setValue (p, "sync", 0.0f);

        pe->getChorusEditor().getKnob ("rate").resetToDefault();
        check ("double-click reset sets the default", std::abs (value (p, "rate") - 0.78f) < 1e-3f);

        editor->setSize (1500, 900);
        check ("editor resizes proportionally", editor->getWidth() == 1500 && p.getEditorSize().x == 1500);
        editor.reset();
    }

    presetDir.deleteRecursively();
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
