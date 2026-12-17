// Plugin-level tests for Delay: parameters, presets, A/B, randomize + undo, locks,
// state, buses, the performance switches (Sync, Freeze) and the expanded + compact
// editors sharing one parameter state.
// Usage: DelayPluginTest

#include "Plugins/Delay/PluginProcessor.h"
#include "Plugins/Delay/PluginEditor.h"
#include "Effects/Delay/DelayCompactEditor.h"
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

    float value (DelayAudioProcessor& p, const char* id)
    {
        auto* prm = p.getState().getParameter (id);
        return prm->convertFrom0to1 (prm->getValue());
    }
    void setValue (DelayAudioProcessor& p, const char* id, float v)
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

    bool processFinite (DelayAudioProcessor& p, int channels, int blocks, int size)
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
    const auto presetDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("LRCDelayTestPresets");
    presetDir.deleteRecursively();

    auto proc = std::make_unique<DelayAudioProcessor> (presetDir);
    auto& p = *proc;
    p.prepareToPlay (48000.0, 512);

    // --- Parameters --------------------------------------------------------------------
    {
        const juce::StringArray expected { "algorithm", "time", "feedback", "tone", "mod", "width", "mix", "sync", "division",
                                           "offset", "lowCut", "highCut", "drive", "duck", "duckRelease", "diffusion", "freeze",
                                           "output", "bandOn", "bandLow", "bandHigh", "bandSolo", "autoGain", "bypass",
                                           "lofi", "shift", "msMode",     // 1.1 appended
                                           "delta" };                     // 1.2 appended
        juce::StringArray ids;
        for (auto* prm : p.getParameters())
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm)) ids.add (r->getParameterID());
        check ("parameter ids are the stable set, in order", ids == expected, ids.joinIntoString (","));
        check ("defaults: Tape, 375 ms, feedback 35, tone 0, mod 15, width 50, mix 30",
               value (p, "algorithm") == 0.0f && std::abs (value (p, "time") - 375.0f) < 1e-2f && std::abs (value (p, "feedback") - 35.0f) < 1e-3f
               && value (p, "tone") == 0.0f && std::abs (value (p, "mod") - 15.0f) < 1e-3f && std::abs (value (p, "width") - 50.0f) < 1e-3f
               && std::abs (value (p, "mix") - 30.0f) < 1e-3f, juce::String (value (p, "time"), 6));
        check ("defaults: sync off at 1/8 D, freeze off, ducking off",
               value (p, "sync") == 0.0f && p.getState().getParameter ("division")->getCurrentValueAsText() == "1/8 D"
               && value (p, "freeze") == 0.0f && value (p, "duck") == 0.0f,
               p.getState().getParameter ("division")->getCurrentValueAsText());
        check ("bypass parameter is reported to the host", p.getBypassParameter() == p.getState().getParameter ("bypass"));
        auto* time = p.getState().getParameter ("time");
        check ("time text: 375 ms and parses typed values",
               time->getText (time->getValue(), 32) == "375 ms" && std::abs (time->convertFrom0to1 (time->getValueForText ("1200")) - 1200.0f) < 0.5f,
               time->getText (time->getValue(), 32));
        check ("time knob is logarithmic (about 141 ms in the middle)", std::abs (time->convertTo0to1 (141.4f) - 0.5f) < 0.01f);
        check ("latency 0, tail reported", p.getLatencySamples() == 0 && p.getTailLengthSeconds() > 0.375);
    }

    // --- Buses ---------------------------------------------------------------------------
    {
        juce::AudioProcessor::BusesLayout mono, monoStereo, stereoMono;
        mono.inputBuses.add (juce::AudioChannelSet::mono()); mono.outputBuses.add (juce::AudioChannelSet::mono());
        monoStereo.inputBuses.add (juce::AudioChannelSet::mono()); monoStereo.outputBuses.add (juce::AudioChannelSet::stereo());
        stereoMono.inputBuses.add (juce::AudioChannelSet::stereo()); stereoMono.outputBuses.add (juce::AudioChannelSet::mono());
        check ("layouts: mono, mono->stereo, stereo supported; stereo->mono not",
               p.checkBusesLayoutSupported (mono) && p.checkBusesLayoutSupported (monoStereo) && ! p.checkBusesLayoutSupported (stereoMono));

        auto m = std::make_unique<DelayAudioProcessor> (presetDir);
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
        check ("mono in / stereo out: the right channel gets the delay", ok && b.getRMSLevel (1, 0, 256) > 0.1f);
        check ("stereo processing stays finite", processFinite (p, 2, 100, 512));
    }

    // --- Mix 0% with unusual other settings is bit-exact ----------------------------------------
    {
        auto q = std::make_unique<DelayAudioProcessor> (presetDir);
        juce::Random rnd (11);
        for (auto* prm : q->getParameters()) prm->setValueNotifyingHost (rnd.nextFloat());
        for (auto* id : { "mix", "bandOn", "bypass" }) q->getState().getParameter (id)->setValueNotifyingHost (0.0f);
        q->getState().getParameter ("output")->setValueNotifyingHost (0.5f);   // 0 dB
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
        check ("mix 0% with random other settings is bit-exact", maxDiff == 0.0f, juce::String (maxDiff));
    }

    // --- Freeze: infinite tail, not part of presets or A/B -------------------------------------
    auto& pm = p.getPresets();
    {
        setValue (p, "freeze", 1.0f);
        check ("freeze reports an infinite tail to the host", processFinite (p, 2, 2, 512) && std::isinf (p.getTailLengthSeconds()));
        pm.loadPreset (pm.indexOf ("Warm Slapback"));
        check ("loading a preset keeps Freeze as it is", value (p, "freeze") == 1.0f);
        p.selectAB (1);
        const bool frozenInB = value (p, "freeze") == 1.0f;
        p.selectAB (0);
        check ("A/B keeps Freeze as it is", frozenInB && value (p, "freeze") == 1.0f);
        setValue (p, "freeze", 0.0f);
        processFinite (p, 2, 2, 512);
        check ("unfrozen: finite tail again", std::isfinite (p.getTailLengthSeconds()));
    }

    // --- Presets -------------------------------------------------------------------------
    {
        check ("at least 15 factory presets", pm.getNumPresets() >= 15, juce::String (pm.getNumPresets()));
        const int idx = pm.indexOf ("Cassette Memory");
        pm.loadPreset (idx);
        check ("loading a factory preset sets its values",
               value (p, "algorithm") == 0.0f && std::abs (value (p, "time") - 420.0f) < 0.05f && std::abs (value (p, "drive") - 55.0f) < 1e-3f && ! pm.isModified());
        check ("missing values in a preset fall back to defaults", value (p, "duck") == 0.0f && std::abs (value (p, "diffusion") - 60.0f) < 1e-3f);
        setValue (p, "feedback", 20.0f);
        check ("changing a value marks the preset modified", pm.isModified());
        setValue (p, "feedback", 55.0f);
        check ("changing it back clears the modified mark", ! pm.isModified());

        pm.loadNext();
        check ("next preset", pm.getCurrentIndex() == idx + 1);
        pm.loadPrevious(); pm.loadPrevious();
        check ("previous preset", pm.getCurrentIndex() == idx - 1);
        pm.loadPreset (0); pm.loadPrevious();
        check ("navigation wraps around", pm.getCurrentIndex() == pm.getNumPresets() - 1);

        pm.loadPreset (pm.indexOf ("Dotted Eighth"));
        check ("a synced preset sets Sync and the note value", value (p, "sync") == 1.0f && value (p, "division") == 7.0f);

        setValue (p, "time", 800.0f);
        juce::String error;
        const bool saved = pm.saveUserPreset ("My Test Preset", &error);
        const auto file = presetDir.getChildFile ("My Test Preset.lrcpreset");
        check ("save user preset writes a file", saved && file.existsAsFile(), error);
        check ("saved preset appears in the list and is current", pm.indexOf ("My Test Preset") >= 0 && pm.getCurrentName() == "My Test Preset" && ! pm.isModified());
        check ("factory names cannot be overwritten", ! pm.saveUserPreset ("Warm Slapback", &error));
        setValue (p, "time", 100.0f);
        pm.loadPreset (pm.indexOf ("My Test Preset"));
        check ("user preset recalls its values", std::abs (value (p, "time") - 800.0f) < 0.1f);

        const auto xml = file.loadFileAsString();
        check ("preset file is versioned XML for lrc.delay", xml.contains ("format=\"1\"") && xml.contains ("effect=\"lrc.delay\"") && xml.contains ("effectVersion=\"1\""));
        check ("preset files never store Freeze or bypass", ! xml.contains ("id=\"freeze\"") && ! xml.contains ("id=\"bypass\""));
        check ("presets of other effects are rejected",
               ! pm.fromXmlString ("<LittleRedCabinPreset format=\"1\" effect=\"lrc.chorus\" name=\"X\"/>").has_value());
        check ("delete user preset", pm.deleteUserPreset (pm.indexOf ("My Test Preset")) && pm.indexOf ("My Test Preset") < 0);
    }

    // --- A/B -------------------------------------------------------------------------------
    {
        pm.loadPreset (pm.indexOf ("Warm Slapback"));
        p.selectAB (1);
        setValue (p, "mix", 80.0f);
        p.selectAB (0);
        const bool aBack = std::abs (value (p, "mix") - 22.0f) < 1e-3f;
        p.selectAB (1);
        check ("A/B keeps two independent settings", aBack && value (p, "mix") == 80.0f);
        p.selectAB (0);
    }

    // --- Randomize, locks, undo ----------------------------------------------------------------
    {
        pm.loadPreset (pm.indexOf ("Warm Slapback"));
        p.setRandomProfile (delay::findProfile ("lush"));
        p.setRandomIntensity (1.0f);
        flushTimers();
        p.getUndoManager().beginNewTransaction();

        p.getLocks().setLocked ("time", true);
        p.randomize (1234);
        const float fb1 = value (p, "feedback"), mix1 = value (p, "mix");
        const float algo = value (p, "algorithm");
        check ("randomize (Lush) picks Diffuse or Digital and stays in the profile ranges",
               (algo == 1.0f || algo == 2.0f) && mix1 >= 25.0f - 1e-3f && mix1 <= 42.0f + 1e-3f && value (p, "width") >= 60.0f - 1e-3f,
               juce::String (algo) + " mix " + juce::String (mix1));
        check ("locked time is untouched", std::abs (value (p, "time") - 110.0f) < 0.01f);
        check ("bypass, sync, division and freeze are never randomized",
               value (p, "bypass") == 0.0f && value (p, "sync") == 0.0f && value (p, "division") == 7.0f && value (p, "freeze") == 0.0f);
        check ("randomize marks the preset modified", pm.isModified());

        flushTimers();
        p.getUndoManager().undo();
        flushTimers();
        check ("undo restores the values before randomize",
               value (p, "algorithm") == 0.0f && std::abs (value (p, "feedback") - 10.0f) < 1e-3f && std::abs (value (p, "mix") - 22.0f) < 1e-3f);
        p.getUndoManager().redo();
        flushTimers();
        check ("redo brings the randomized values back", std::abs (value (p, "feedback") - fb1) < 1e-3f && std::abs (value (p, "mix") - mix1) < 1e-3f);

        pm.loadPreset (pm.indexOf ("Warm Slapback"));
        p.randomize (1234);
        check ("same seed from the same start gives the same result", std::abs (value (p, "feedback") - fb1) < 1e-4f && std::abs (value (p, "mix") - mix1) < 1e-4f);

        // Performance switches stay as the user set them
        pm.loadPreset (pm.indexOf ("Dotted Eighth"));
        setValue (p, "freeze", 1.0f);
        p.randomize (4321);
        check ("randomize keeps Sync, the note value and Freeze", value (p, "sync") == 1.0f && value (p, "division") == 7.0f && value (p, "freeze") == 1.0f);
        setValue (p, "freeze", 0.0f);

        pm.loadPreset (pm.indexOf ("Warm Slapback"));
        p.getLocks().setLocked ("algorithm", true);
        p.randomize (99);
        check ("algorithm lock keeps the algorithm", value (p, "algorithm") == 0.0f);
        p.getLocks().setLocked ("algorithm", false);

        pm.loadPreset (pm.indexOf ("Warm Slapback"));
        p.getLocks().setModuleLocked (true);
        p.randomize (77);
        check ("module lock: randomize changes nothing", ! pm.isModified());
        p.getLocks().setModuleLocked (false);

        pm.loadPreset (pm.indexOf ("Warm Slapback"));
        p.setRandomIntensity (0.0f);
        p.randomize (55);
        check ("intensity 0 keeps the current values", ! pm.isModified());
        p.setRandomIntensity (0.75f);

        bool allProfiles = true;
        for (const auto& prof : delay::randomizationProfiles())
        {
            p.setRandomProfile (delay::findProfile (prof.id));
            for (std::uint64_t s = 1; s <= 5; ++s) { p.randomize (s * 101); allProfiles &= processFinite (p, 2, 4, 512); }
        }
        check ("every profile's random settings process finitely", allProfiles);
    }

    // --- State ---------------------------------------------------------------------------------
    {
        pm.loadPreset (pm.indexOf ("Wide Keys"));
        setValue (p, "offset", -22.0f);
        p.setRandomProfile (delay::findProfile ("vintage"));
        p.setAdvancedOpen (true);
        p.selectAB (1);
        setValue (p, "mix", 12.0f);
        juce::MemoryBlock state;
        p.getStateInformation (state);

        auto q = std::make_unique<DelayAudioProcessor> (presetDir);
        q->setStateInformation (state.getData(), (int) state.getSize());
        bool same = true;
        for (auto* id : { "algorithm", "time", "feedback", "tone", "mod", "width", "mix", "offset", "highCut", "duck", "diffusion" })
            same &= std::abs (value (p, id) - value (*q, id)) < 1e-4f;
        check ("state restores all parameters", same);
        check ("state restores preset name and modified mark", q->getPresets().getCurrentName() == "Wide Keys" && q->getPresets().isModified());
        check ("state restores locks, profile, advanced view and A/B slot",
               q->getLocks().isLocked ("time") && q->getRandomProfile() == delay::findProfile ("vintage")
               && q->isAdvancedOpen() && q->getAB().getActive() == 1);
        q->selectAB (0);
        check ("restored A slot holds the A settings", std::abs (value (*q, "offset") + 22.0f) < 1e-3f && value (*q, "mix") != 12.0f);
        q->setStateInformation ("garbage", 7);
        check ("garbage state is ignored", std::abs (value (*q, "offset") + 22.0f) < 1e-3f);
        check ("state before processing works", [] { DelayAudioProcessor fresh; juce::MemoryBlock m; fresh.getStateInformation (m); return m.getSize() > 0; }());
        p.selectAB (0);
        p.getLocks().setLocked ("time", false);
    }

    // --- Focus band and auto gain -------------------------------------------------------
    {
        check ("auto gain is on by default, the band off", value (p, "autoGain") == 1.0f && value (p, "bandOn") == 0.0f);
        setValue (p, "autoGain", 0.0f);
        setValue (p, "bandSolo", 1.0f);
        pm.loadPreset (pm.indexOf ("Fog Bank"));
        check ("presets keep the user's auto gain and band solo", value (p, "autoGain") == 0.0f && value (p, "bandSolo") == 1.0f);

        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        auto* pe = dynamic_cast<DelayPluginEditor*> (ed.get());
        auto& strip = pe->getDelayEditor().getBandStrip();
        strip.setBand (500.0f, 2500.0f);
        check ("band strip sets both edges as one gesture", std::abs (value (p, "bandLow") - 500.0f) < 0.5f && std::abs (value (p, "bandHigh") - 2500.0f) < 1.0f);
        ed.reset();

        setValue (p, "bandOn", 0.0f);
        setValue (p, "bandSolo", 0.0f);
        setValue (p, "autoGain", 1.0f);
    }

    // --- Editors: expanded and compact share one parameter state ---------------------------------
    {
        pm.loadPreset (pm.indexOf ("Warm Slapback"));
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        auto* pe = dynamic_cast<DelayPluginEditor*> (editor.get());
        auto& ex = pe->getDelayEditor();
        delay::DelayCompactEditor compact (p.getUiContext(), p.getDsp().getVisualState());
        check ("editor opens at 1200 x 600 or the saved size", pe != nullptr && editor->getWidth() >= 840);

        compact.getTimeKnob().setNormalisedAsGesture (0.75f);
        const float t = value (p, "time");
        check ("compact Time knob changes the parameter", std::abs (p.getState().getParameter ("time")->getValue() - 0.75f) < 1e-3f);
        check ("expanded Time knob follows immediately", std::abs (ex.getKnob ("time").getPlainValue() - t) < 0.01f);
        ex.getKnob ("mix").setNormalisedAsGesture (0.6f);
        check ("compact Mix knob follows the expanded one", std::abs (compact.getMixKnob().getPlainValue() - 60.0f) < 0.01f);
        compact.cycleAlgorithm();
        check ("compact algorithm button cycles the algorithm", value (p, "algorithm") == 1.0f);
        check ("mode column follows the algorithm", ex.getModeColumn().getSelectedIndex() == 1);
        ex.getModeColumn().getKey (2).onClick();
        check ("mode column key picks the algorithm", value (p, "algorithm") == 2.0f && ex.getModeColumn().getSelectedIndex() == 2);
        check ("mode column has one key per algorithm", ex.getModeColumn().getNumModes() == 3
                                                      && ex.getModeColumn().getKey (0).getTitle() == "TAPE");
        ex.getModeColumn().getKey (1).onClick();

        ex.refreshStates();
        check ("Diffusion is only active for Diffuse", ! ex.getKnob ("diffusion").isEnabled());
        setValue (p, "algorithm", 2.0f);
        ex.refreshStates();
        check ("... and enabled with Diffuse", ex.getKnob ("diffusion").isEnabled());
        check ("Release is only active while Ducking is on", ! ex.getKnob ("duckRelease").isEnabled());
        setValue (p, "duck", 50.0f);
        ex.refreshStates();
        check ("... and enabled with Ducking", ex.getKnob ("duckRelease").isEnabled());

        setValue (p, "sync", 1.0f);
        setValue (p, "division", 8.0f);
        ex.refreshStates();
        juce::Timer::callPendingTimersSynchronously();
        check ("sync swaps the Time knob for the note value (expanded)",
               ! ex.getKnob ("time").isVisible() && ex.getKnob ("division").isVisible() && ex.getKnob ("division").getValueText() == "1/4",
               ex.getKnob ("division").getValueText());
        check ("sync swaps the Time knob for the note value (compact)",
               [&] { for (int i = 0; i < 5 && compact.getTimeKnob().getParameterId() != "division"; ++i) { juce::Thread::sleep (120); juce::Timer::callPendingTimersSynchronously(); }
                     return compact.getTimeKnob().getParameterId() == "division"; }());
        setValue (p, "sync", 0.0f);

        setValue (p, "freeze", 1.0f);
        check ("Feedback shows Frozen while frozen", ex.getKnob ("feedback").getValueText() == "Frozen");
        setValue (p, "freeze", 0.0f);
        setValue (p, "width", 100.0f);
        check ("Width names its ends (Ping-pong)", ex.getKnob ("width").getValueText() == "Ping-pong");

        ex.getKnob ("time").resetToDefault();
        check ("double-click reset sets the default", std::abs (value (p, "time") - 375.0f) < 0.05f);

        // The echo display follows the DSP: ping-pong at 250 ms, left first
        setValue (p, "algorithm", 1.0f);
        setValue (p, "time", 250.0f);
        setValue (p, "feedback", 50.0f);
        setValue (p, "offset", 0.0f);
        processFinite (p, 2, 30, 512);
        auto& viz = ex.getVisualizer();
        viz.advance (0.02);
        bool leftFirst = false, rightSecond = false, noRightFirst = true;
        for (int i = 0; i < viz.getNumEchoes(); ++i)
        {
            const auto& e = viz.getEcho (i);
            if (std::abs (e.seconds - 0.25f) < 0.002f) { if (e.lane == 0) leftFirst = true; else noRightFirst = false; }
            if (std::abs (e.seconds - 0.5f) < 0.002f && e.lane == 1) rightSecond = true;
        }
        check ("echo display: ping-pong repeats alternate (L at 250 ms, R at 500 ms)", leftFirst && rightSecond && noRightFirst,
               juce::String (viz.getNumEchoes()) + " echoes");

        editor->setSize (1500, 900);
        check ("editor resizes proportionally", editor->getWidth() == 1500 && p.getEditorSize().x == 1500);
        editor.reset();
    }

    // --- Eko 1.1: loop filter display, M/S selector, Lo-Fi / Shift --------------------------------
    {
        pm.loadPreset (pm.indexOf ("Warm Slapback"));
        std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
        auto& ex = dynamic_cast<DelayPluginEditor*> (editor.get())->getDelayEditor();
        ex.setAdvancedOpen (true);
        auto& fv = ex.getFilterView();
        check ("the display starts on ECHOES", ! ex.isFilterTabShown() && ex.getVisualizer().isVisible() && ! fv.isVisible());
        ex.showFilterTab (true);
        check ("the FILTER tab shows the loop filter", ex.isFilterTabShown() && fv.isVisible() && ! ex.getVisualizer().isVisible());

        using H = delay::LoopFilterView::Handle;
        auto drag = [&] (H h, juce::Point<float> by, bool shift = false)
        {
            const auto from = fv.handlePosition (h);
            const auto mods = shift ? juce::ModifierKeys (juce::ModifierKeys::shiftModifier | juce::ModifierKeys::leftButtonModifier)
                                    : juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
            auto ev = [&] (juce::Point<float> pos, int clicks)
            {
                return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos, mods, 1.0f, 0, 0, 0, 0, &fv, &fv,
                                         juce::Time::getCurrentTime(), from, juce::Time::getCurrentTime(), clicks, false);
            };
            fv.mouseDown (ev (from, 1));
            fv.mouseDrag (ev (from + by, 1));
            fv.mouseUp (ev (from + by, 1));
        };

        const float lc0 = value (p, "lowCut"), hc0 = value (p, "highCut"), tone0 = value (p, "tone");
        check ("each handle is found where it is drawn",
               fv.hitTest (fv.handlePosition (H::lowCut)) == H::lowCut && fv.hitTest (fv.handlePosition (H::highCut)) == H::highCut
               && fv.hitTest (fv.handlePosition (H::tone)) == H::tone);
        const float oneOctave = fv.xForHz (2.0f * lc0) - fv.xForHz (lc0);
        flushTimers();
        p.getUndoManager().beginNewTransaction();
        drag (H::lowCut, { oneOctave, 0.0f });
        check ("dragging the Low Cut handle one octave right doubles Low Cut", std::abs (value (p, "lowCut") / lc0 - 2.0f) < 0.03f,
               juce::String (value (p, "lowCut")));
        drag (H::highCut, { -oneOctave, 0.0f });
        check ("dragging the High Cut handle one octave left halves High Cut", std::abs (value (p, "highCut") / hc0 - 0.5f) < 0.01f,
               juce::String (value (p, "highCut")));
        drag (H::tone, { 0.0f, -20.0f });
        check ("dragging the Tone point up makes the loop brighter", value (p, "tone") > tone0 + 5.0f, juce::String (value (p, "tone")));
        const float tone1 = value (p, "tone");
        drag (H::tone, { 0.0f, 20.0f }, true);
        check ("Shift drags the Tone point finely", value (p, "tone") < tone1 && value (p, "tone") > tone1 - 5.0f, juce::String (value (p, "tone")));
        check ("the knobs follow the display", std::abs (ex.getKnob ("lowCut").getPlainValue() - value (p, "lowCut")) < 0.01f);
        flushTimers();
        p.getUndoManager().beginNewTransaction();
        drag (H::lowCut, { -oneOctave, 0.0f });
        flushTimers();
        p.getUndoManager().undo();
        check ("a handle drag is one undo step", std::abs (value (p, "lowCut") / lc0 - 2.0f) < 0.03f, juce::String (value (p, "lowCut")));

        // the curve the display draws is the loop's response
        const float mid = std::sqrt (value (p, "lowCut") * value (p, "highCut"));
        const float expectedY = fv.yForDb (delay::loopFilterResponseDb ((delay::Algorithm) (int) value (p, "algorithm"), value (p, "lowCut"),
                                                                        value (p, "highCut"), value (p, "tone") * 0.01f, mid));
        check ("the Tone point sits on the response curve", std::abs (fv.handlePosition (H::tone).y - expectedY) < 0.01f);

        // M/S selector
        ex.getMsControl().select (2);
        check ("M/S selector sets Side", value (p, "msMode") == 2.0f);
        ex.getMsControl().select (0);

        check ("Shift shows Off at 0 and intervals in semitones",
               ex.getKnob ("shift").getValueText() == "Off" && [&] { setValue (p, "shift", 7.0f); return ex.getKnob ("shift").getValueText() == "+7 st"; }(),
               ex.getKnob ("shift").getValueText());
        setValue (p, "shift", 0.0f);
        ex.showFilterTab (false);
        editor.reset();

        // Randomize: Shift only on musical intervals, and only where a profile allows it
        bool intervalsOnly = true, quietProfilesNoShift = true, anyShift = false;
        for (const auto& prof : delay::randomizationProfiles())
        {
            p.setRandomProfile (delay::findProfile (prof.id));
            for (std::uint64_t seed = 1; seed <= 40; ++seed)
            {
                p.randomize (seed * 7919);
                const float sh = value (p, "shift");
                intervalsOnly &= std::abs (sh) < 0.01f || std::abs (std::abs (sh) - 12.0f) < 0.01f || std::abs (std::abs (sh) - 7.0f) < 0.01f
                                 || std::abs (std::abs (sh) - 5.0f) < 0.01f;
                if (prof.id != "dreamy" && prof.id != "experimental") quietProfilesNoShift &= sh == 0.0f;
                anyShift |= sh != 0.0f;
            }
        }
        check ("randomized Shift lands on octaves, fifths and fourths only", intervalsOnly && anyShift);
        check ("only Dreamy and Experimental randomize Shift", quietProfilesNoShift);
        p.setRandomProfile (delay::findProfile ("subtle"));

        // A 1.0 state (no lofi / shift / msMode) loads with the 1.1 controls at their defaults,
        // so old projects sound exactly as before
        setValue (p, "lofi", 40.0f); setValue (p, "shift", 12.0f); setValue (p, "msMode", 2.0f);
        juce::MemoryBlock block;
        p.getStateInformation (block);
        auto xml = juce::AudioProcessor::getXmlFromBinary (block.getData(), (int) block.getSize());
        int removed = 0;
        if (xml != nullptr)
            for (auto* tag : { "lofi", "shift", "msMode" })
                for (auto* e : xml->getChildIterator())
                    if (auto* prm = e->getChildByAttribute ("id", tag)) { e->removeChildElement (prm, true); ++removed; break; }
                    else if (e->getStringAttribute ("id") == tag) { xml->removeChildElement (e, true); ++removed; break; }
        juce::MemoryBlock old;
        if (xml != nullptr) juce::AudioProcessor::copyXmlToBinary (*xml, old);
        p.setStateInformation (old.getData(), (int) old.getSize());
        check ("a 1.0 project loads with Lo-Fi, Shift and M/S at their defaults",
               removed == 3 && value (p, "lofi") == 0.0f && value (p, "shift") == 0.0f && value (p, "msMode") == 0.0f,
               juce::String (removed) + " removed; " + juce::String (value (p, "lofi")) + " / " + juce::String (value (p, "shift")) + " / " + juce::String (value (p, "msMode")));
        check ("1.1 controls process finitely together", [&] { setValue (p, "lofi", 70.0f); setValue (p, "shift", -12.0f); setValue (p, "msMode", 1.0f);
                                                               const bool ok = processFinite (p, 2, 40, 512);
                                                               setValue (p, "lofi", 0.0f); setValue (p, "shift", 0.0f); setValue (p, "msMode", 0.0f); return ok; }());
    }

    presetDir.deleteRecursively();
    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
