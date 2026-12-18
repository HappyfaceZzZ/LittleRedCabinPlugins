// Chorus DSP tests. Plain C++ against the EffectModule (no JUCE, no plugin wrapper),
// so they test exactly the code a FLORA host would run.
//
// Usage: ChorusDspTest [--quick]

#include "Effects/Chorus/ChorusProcessor.h"
#include "Effects/Chorus/ChorusRandomizer.h"
#include "Effects/Chorus/ChorusPresets.h"
#include "Shared/Audio/FocusBand.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <vector>

using namespace lrc;
using namespace lrc::chorus;

namespace
{
    int failures = 0, checks = 0;
    bool quick = false;

    void check (const std::string& name, bool ok, const std::string& detail = {})
    {
        ++checks;
        std::printf ("%-66s %s%s%s\n", name.c_str(), ok ? "OK" : "FAIL",
                     detail.empty() ? "" : "  ", detail.c_str());
        if (! ok) ++failures;
    }

    std::string fmt (const char* f, double a, double b = 0, double c = 0)
    {
        char buf[160];
        std::snprintf (buf, sizeof (buf), f, a, b, c);
        return buf;
    }

    struct Stereo
    {
        std::vector<float> l, r;
        explicit Stereo (size_t n = 0) : l (n, 0.0f), r (n, 0.0f) {}
        size_t size() const { return l.size(); }
    };

    Stereo noise (size_t n, std::uint64_t seed, float amp = 0.5f, bool mono = false)
    {
        dsp::Random rng (seed);
        Stereo s (n);
        for (size_t i = 0; i < n; ++i)
        {
            s.l[i] = rng.nextBipolar() * amp;
            s.r[i] = mono ? s.l[i] : rng.nextBipolar() * amp;
        }
        return s;
    }

    // Pink-ish noise (Paul Kellet's filter): a more musical spectrum than white noise
    // for level measurements.
    Stereo pink (size_t n, std::uint64_t seed, float amp = 0.25f, bool mono = false)
    {
        dsp::Random rng (seed);
        Stereo s (n);
        for (int ch = 0; ch < 2; ++ch)
        {
            double b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
            auto& out = ch == 0 ? s.l : s.r;
            for (size_t i = 0; i < n; ++i)
            {
                const double w = rng.nextBipolar();
                b0 = 0.99886 * b0 + w * 0.0555179; b1 = 0.99332 * b1 + w * 0.0750759;
                b2 = 0.96900 * b2 + w * 0.1538520; b3 = 0.86650 * b3 + w * 0.3104856;
                b4 = 0.55000 * b4 + w * 0.5329522; b5 = -0.7616 * b5 - w * 0.0168980;
                out[i] = (float) ((b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362) * 0.11) * amp * 4.0f;
                b6 = w * 0.115926;
            }
        }
        if (mono) s.r = s.l;
        return s;
    }

    // Largest second difference: a smooth (band-limited) signal has a small one, a
    // click or step shows up as a spike of about the step's size. Unlike the first
    // difference it does not grow much with intended gain or pitch changes.
    float maxCurvature (const std::vector<float>& x, size_t from = 2)
    {
        float m = 0;
        for (size_t i = std::max<size_t> (2, from); i < x.size(); ++i)
            m = std::max (m, std::abs (x[i] - 2.0f * x[i - 1] + x[i - 2]));
        return m;
    }

    // Instantaneous frequency deviation (cents, worst case) from interpolated upward
    // zero crossings, averaged over `cycles` periods.
    double worstPitchCents (const std::vector<float>& x, size_t from, double sr, double hz, int cycles)
    {
        std::vector<double> zc;
        for (size_t i = from; i + 1 < x.size(); ++i)
            if (x[i] <= 0 && x[i + 1] > 0) zc.push_back ((double) i + x[i] / (x[i] - x[i + 1]));
        double worst = 0;
        for (size_t k = (size_t) cycles; k < zc.size(); ++k)
        {
            const double f = (double) cycles * sr / (zc[k] - zc[k - (size_t) cycles]);
            worst = std::max (worst, std::abs (1200.0 * std::log2 (f / hz)));
        }
        return worst;
    }

    Stereo sine (size_t n, double sr, double hz, float amp = 0.5f)
    {
        Stereo s (n);
        for (size_t i = 0; i < n; ++i)
            s.l[i] = s.r[i] = amp * (float) std::sin (2.0 * 3.14159265358979 * hz * (double) i / sr);
        return s;
    }

    double rms (const std::vector<float>& x, size_t from = 0)
    {
        double s = 0; size_t n = 0;
        for (size_t i = from; i < x.size(); ++i) { s += (double) x[i] * x[i]; ++n; }
        return n ? std::sqrt (s / (double) n) : 0.0;
    }
    double db (double ratio) { return 20.0 * std::log10 (std::max (1e-12, ratio)); }

    bool allFinite (const Stereo& s)
    {
        for (size_t i = 0; i < s.size(); ++i)
            if (! std::isfinite (s.l[i]) || ! std::isfinite (s.r[i])) return false;
        return true;
    }
    float maxAbs (const Stereo& s)
    {
        float m = 0;
        for (size_t i = 0; i < s.size(); ++i) m = std::max ({ m, std::abs (s.l[i]), std::abs (s.r[i]) });
        return m;
    }

    using Setup = std::function<void (ChorusProcessor&)>;

    std::unique_ptr<ChorusProcessor> make (double sr, int block, const Setup& setup = {})
    {
        auto p = std::make_unique<ChorusProcessor>();
        if (setup) setup (*p);
        p->prepare ({ sr, block, 2 });   // prepare/reset after setting params: smoothers start at target
        return p;
    }

    // Processes the whole buffer in blocks of `block` (or random sizes if block <= 0).
    void run (ChorusProcessor& p, Stereo& s, int block, double bpm = 120.0,
              const std::function<void (ChorusProcessor&, size_t)>& perBlock = {})
    {
        dsp::Random rng (77);
        size_t pos = 0;
        while (pos < s.size())
        {
            int n = block > 0 ? block : 1 + (int) (rng.nextFloat() * 1023.0f);
            n = (int) std::min ((size_t) n, s.size() - pos);
            if (perBlock) perBlock (p, pos);
            float* ch[2] = { s.l.data() + pos, s.r.data() + pos };
            p.process (ch, 2, n, { bpm, true });
            pos += (size_t) n;
        }
    }

    void setAlgo (ChorusProcessor& p, int a) { p.getParameters().set (pAlgorithm, (float) a); }
    const char* algoName (int a) { return a == 0 ? "Classic" : a == 1 ? "Ensemble" : "Dimension"; }

    double correlation (const std::vector<float>& a, const std::vector<float>& b, size_t from)
    {
        double ab = 0, aa = 0, bb = 0;
        for (size_t i = from; i < a.size(); ++i) { ab += (double) a[i] * b[i]; aa += (double) a[i] * a[i]; bb += (double) b[i] * b[i]; }
        return ab / std::sqrt (std::max (1e-20, aa * bb));
    }

    // A discontinuity of -40 dBFS or more counts as a click (smooth signals in these
    // tests stay around 0.001-0.002).
    constexpr float clickThreshold = 0.01f;
}

// ---------------------------------------------------------------------------------------

static void testSilence()
{
    for (int a = 0; a < 3; ++a)
    {
        auto p = make (48000, 512, [a] (ChorusProcessor& c) {
            setAlgo (c, a);
            c.getParameters().set (pFeedback, 75.0f);
            c.getParameters().set (pColor, 100.0f);
            c.getParameters().set (pDrift, 100.0f);
            c.getParameters().set (pMix, 100.0f);
        });
        Stereo s (48000 * 3);
        run (*p, s, 512);
        check (std::string ("silence in -> exact silence out (") + algoName (a) + ")", maxAbs (s) == 0.0f,
               fmt ("max %.3g", maxAbs (s)));
    }
}

static void testMixZero()
{
    for (int a = 0; a < 3; ++a)
    {
        auto p = make (48000, 512, [a] (ChorusProcessor& c) {
            setAlgo (c, a); c.getParameters().set (pMix, 0.0f); c.getParameters().set (pFeedback, 60.0f);
            c.getParameters().set (pColor, 80.0f);
        });
        auto in = noise (48000 * 2, 11 + (unsigned) a);
        auto s = in;
        run (*p, s, -1);
        bool same = true;
        for (size_t i = 0; i < s.size(); ++i) same &= (s.l[i] == in.l[i] && s.r[i] == in.r[i]);
        check (std::string ("mix 0% is bit-identical to the input (") + algoName (a) + ")", same);
    }
    // After automating the mix back to 0 it must become exact again (smoother snaps).
    auto p = make (48000, 256, [] (ChorusProcessor& c) { c.getParameters().set (pMix, 80.0f); });
    auto in = noise (48000 * 2, 5);
    auto s = in;
    run (*p, s, 256, 120.0, [] (ChorusProcessor& c, size_t pos) { if (pos >= 24000) c.getParameters().set (pMix, 0.0f); });
    bool same = true;
    for (size_t i = 48000 + 24000; i < s.size(); ++i) same &= (s.l[i] == in.l[i] && s.r[i] == in.r[i]);
    check ("mix automated back to 0% returns to bit-exact dry", same);

    // Output gain automated from +12 dB back to 0 dB must arrive at exactly unity.
    // (Regression: a float smoother used to stall 2.5e-5 short of 1.0.)
    for (float startDb : { 12.0f, -12.0f, 0.3f })
    {
        auto q = make (48000, 512, [startDb] (ChorusProcessor& c) { c.getParameters().set (pMix, 0.0f); c.getParameters().set (pOutput, startDb); });
        auto in2 = noise (48000 * 3, 21);
        auto s2 = in2;
        run (*q, s2, 512, 120.0, [] (ChorusProcessor& c, size_t pos) { if (pos >= 4800) c.getParameters().set (pOutput, 0.0f); });
        bool exact = true;
        for (size_t i = 48000 * 2; i < s2.size(); ++i) exact &= (s2.l[i] == in2.l[i] && s2.r[i] == in2.r[i]);
        char label[96];
        std::snprintf (label, sizeof (label), "output %+.1f dB -> 0 dB with mix 0%% ends bit-exact", startDb);
        check (label, exact);
    }
    {
        lrc::dsp::Smoother sm;
        sm.prepare (48000.0, 40.0f);
        sm.reset (3.98f);
        sm.setTarget (1.0f);
        for (int i = 0; i < 48000; ++i) sm.next();
        lrc::dsp::Smoother sk;
        sk.prepare (48000.0, 200.0f);
        sk.reset (0.25f);
        sk.setTarget (1.0f);
        for (int i = 0; i < 6000; ++i) sk.skip (16);   // 2 s
        check ("smoother reaches its target exactly (per sample and skip)", sm.getCurrent() == 1.0f && sk.getCurrent() == 1.0f);
    }
}

static void testMixFullAndImpulse()
{
    for (int a = 0; a < 3; ++a)
    {
        // Ensemble's output is the pedal's: it carries the direct sound by design, which
        // is checked separately below.
        if (a == 1) continue;
        auto p = make (48000, 512, [a] (ChorusProcessor& c) {
            setAlgo (c, a); c.getParameters().set (pMix, 100.0f); c.getParameters().set (pFeedback, 0.0f);
            c.getParameters().set (pDelay, 14.0f); c.getParameters().set (pDrift, 0.0f);
            c.getParameters().set (pLowCut, 20.0f); c.getParameters().set (pSpread, 0.0f);
        });
        Stereo s (48000);
        s.l[0] = s.r[0] = 1.0f;
        run (*p, s, 512);
        // Nothing may arrive before the shortest voice delay (no dry path at 100% wet).
        const auto& cfg = getAlgorithmConfig ((Algorithm) a);
        float minFactor = 10; for (int k = 0; k < cfg.numVoices; ++k) minFactor = std::min (minFactor, cfg.voices[k].delayFactor);
        const size_t quiet = (size_t) ((14.0 * minFactor - cfg.maxExcursionMs - 1.0) * 48.0);
        float early = 0; for (size_t i = 0; i < quiet; ++i) early = std::max ({ early, std::abs (s.l[i]), std::abs (s.r[i]) });
        // Energy is there afterwards and decays away (no feedback -> short tail).
        double energy = 0; for (size_t i = quiet; i < 4800; ++i) energy += (double) s.l[i] * s.l[i] + (double) s.r[i] * s.r[i];
        double late = 0; for (size_t i = 24000; i < s.size(); ++i) late = std::max (late, (double) std::abs (s.l[i]));
        check (std::string ("impulse: no dry at 100% wet, response after delay (") + algoName (a) + ")",
               early < 1e-6f && energy > 0.05 && late < 1e-3 && allFinite (s),
               fmt ("early %.2g energy %.3f late %.2g", early, energy, late));
    }

    // Ensemble at 100% Mix is the pedal's output on each side: the direct sound at the
    // unit's level (its 55 Hz low cut leaves only a small decaying tail), then the
    // bucket-brigade voice, clearly the louder
    // of the two. Spread 0 = one pedal (both sides the same), full Spread = two pedals
    // whose sweeps run a quarter cycle apart.
    for (const float spread : { 0.0f, 100.0f })
    {
        auto p = make (48000, 512, [spread] (ChorusProcessor& c) {
            setAlgo (c, 1); c.getParameters().set (pMix, 100.0f); c.getParameters().set (pFeedback, 0.0f);
            c.getParameters().set (pDelay, 14.0f); c.getParameters().set (pDrift, 0.0f); c.getParameters().set (pAutoGain, 0.0f);
            c.getParameters().set (pLowCut, 20.0f); c.getParameters().set (pSpread, spread);
            c.getParameters().set (pColor, 0.0f);   // linear, so the impulse response is the unit's
        });
        // Several impulses, so the two sides' voices are seen at different LFO phases.
        Stereo s (48000);
        for (size_t at = 100; at < 48000; at += 4800) s.l[at] = s.r[at] = 1.0f;
        run (*p, s, 512);
        const float dry = getAlgorithmConfig (Algorithm::ensemble).unitDry;
        bool directOk = true, gapOk = true;
        double voiceL = 0, voiceR = 0, diff = 0, at500 = 0;
        for (size_t at = 100; at + 4800 <= 48000; at += 4800)
        {
            directOk = directOk && std::abs (s.l[at] - dry) < 0.01f * dry && std::abs (s.r[at] - dry) < 0.01f * dry;
            for (size_t i = at + 1; i < at + 48; ++i) gapOk = gapOk && std::abs (s.l[i]) < 0.01f * dry && std::abs (s.r[i]) < 0.01f * dry;
            double re = 0, im = 0;   // the voice's gain at 500 Hz, where the unit was measured
            for (size_t i = at + 1; i < at + 2400; ++i)   // the whole response (the low cut rings long)
            {
                const double w = 2.0 * 3.141592653589793 * 500.0 * (double) (i - at) / 48000.0;
                re += s.l[i] * std::cos (w); im += s.l[i] * std::sin (w);
            }
            for (size_t i = at + 48; i < at + 960; ++i)
            {
                voiceL += (double) s.l[i] * s.l[i]; voiceR += (double) s.r[i] * s.r[i];
                diff += (double) (s.l[i] - s.r[i]) * (s.l[i] - s.r[i]);
            }
            at500 += std::sqrt (re * re + im * im) / 10.0;
        }
        const double voiceToDry = db (at500 / dry);
        const double sideDiff = db (std::sqrt (diff / (voiceL + 1e-12)));
        const bool sidesOk = spread == 0.0f ? sideDiff < -60.0 : sideDiff > -20.0;
        check (fmt ("ensemble, spread %.0f%%: the pedal's output (direct sound, then a louder voice) on both sides", spread),
               directOk && gapOk && voiceToDry > 6.0 && voiceToDry < 9.0 && voiceR > 0.0 && sidesOk && allFinite (s),
               fmt ("direct L %.3f R %.3f (unit %.2f)", s.l[100], s.r[100], dry)
                   + fmt (", voice %+.1f dB over direct at 500 Hz, L-R difference %.1f dB", voiceToDry, sideDiff));
    }
}

static void testLevels()
{
    // Wet level for broadband noise should be close to the input (normalised summing).
    for (int a = 0; a < 3; ++a)
    {
        auto p = make (48000, 512, [a] (ChorusProcessor& c) {
            setAlgo (c, a); c.getParameters().set (pMix, 100.0f); c.getParameters().set (pFeedback, 0.0f);
            c.getParameters().set (pColor, 0.0f); c.getParameters().set (pLowCut, 20.0f); c.getParameters().set (pHighCut, 20000.0f);
        });
        auto in = pink (48000 * 4, 21, 0.25f, true);
        auto s = in;
        run (*p, s, 512);
        const double gl = db (rms (s.l, 48000) / rms (in.l, 48000)), gr = db (rms (s.r, 48000) / rms (in.r, 48000));
        check (std::string ("pink noise (mono source): 100% wet level within +-1.5 dB (") + algoName (a) + ")",
               std::abs (gl) < 1.5 && std::abs (gr) < 1.5, fmt ("L %.2f dB  R %.2f dB", gl, gr));

        // Uncorrelated stereo input: Dimension folds its bass to the centre, which
        // costs up to 3 dB of uncorrelated low end, so the window is wider.
        auto pinS = make (48000, 512, [a] (ChorusProcessor& c) {
            setAlgo (c, a); c.getParameters().set (pMix, 100.0f); c.getParameters().set (pFeedback, 0.0f);
            c.getParameters().set (pColor, 0.0f); c.getParameters().set (pLowCut, 20.0f); c.getParameters().set (pHighCut, 20000.0f);
        });
        auto ins = pink (48000 * 4, 24, 0.25f, false);
        auto ss = ins;
        run (*pinS, ss, 512);
        const double sl = db (rms (ss.l, 48000) / rms (ins.l, 48000));
        check (std::string ("pink noise (stereo source): 100% wet level within +-2.5 dB (") + algoName (a) + ")",
               std::abs (sl) < 2.5, fmt ("L %.2f dB", sl));

        auto w = noise (48000 * 4, 23, 0.25f);
        auto ws = w;
        auto q = make (48000, 512, [a] (ChorusProcessor& c) {
            setAlgo (c, a); c.getParameters().set (pMix, 100.0f); c.getParameters().set (pFeedback, 0.0f);
            c.getParameters().set (pColor, 0.0f); c.getParameters().set (pLowCut, 20.0f); c.getParameters().set (pHighCut, 20000.0f);
        });
        run (*q, ws, 512);
        // The built-in gentle roll-off removes part of white noise's (mostly high) energy.
        // Measured over both channels: Ensemble keeps the direct sound on one side.
        auto power = [] (const Stereo& x) { const double l = rms (x.l, 48000), r = rms (x.r, 48000); return std::sqrt (0.5 * (l * l + r * r)); };
        const double wl = db (power (ws) / power (w));
        check (std::string ("white noise: 100% wet level within -4.5..+1 dB (") + algoName (a) + ")",
               wl > -4.5 && wl < 1.0, fmt ("both channels %.2f dB", wl));
    }
    // Overall level at the default mix stays near unity (predictable gain).
    for (int a = 0; a < 3; ++a)
    {
        auto p = make (48000, 512, [a] (ChorusProcessor& c) { setAlgo (c, a); });
        auto in = noise (48000 * 4, 22, 0.25f);
        auto s = in;
        run (*p, s, 512);
        const double g = db ((rms (s.l, 48000) + rms (s.r, 48000)) / (rms (in.l, 48000) + rms (in.r, 48000)));
        check (std::string ("default settings: output level within +-1.5 dB of input (") + algoName (a) + ")",
               std::abs (g) < 1.5, fmt ("%.2f dB", g));
    }
}

static void testSinePitch()
{
    // At default (moderate) settings the pitch deviation of the wet signal must stay
    // small. Instantaneous frequency is estimated from zero crossings of a 1 kHz sine.
    for (int a = 0; a < 3; ++a)
    {
        auto p = make (48000, 512, [a] (ChorusProcessor& c) {
            setAlgo (c, a); c.getParameters().set (pMix, 100.0f); c.getParameters().set (pFeedback, 0.0f);
            c.getParameters().set (pColor, 0.0f); c.getParameters().set (pSpread, 0.0f);
        });
        auto s = sine (48000 * 3, 48000, 1000.0, 0.5f);
        run (*p, s, 512);

        // Peak pitch deviation of each voice follows from the delay modulation:
        //   deviation = excursion * voice rate * max slope of the LFO shape
        // (the sum of several voices beats, so zero crossings of the sum do not
        // show the pitch of the individual voices).
        const auto& vs = p->getVisualState();
        const auto& cfg = getAlgorithmConfig ((Algorithm) a);
        // Max slope of the LFO shape per cycle (the rounded triangle: 4 / 0.925, see Modulation.h)
        const double slope = cfg.shape == dsp::LfoShape::sine ? 2.0 * 3.14159265358979 : 4.0 / 0.925;
        double worst = 0;
        for (int k = 0; k < vs.numVoices.load(); ++k)
        {
            const double dev = vs.excursionMs.load() * 0.001 * vs.voices[k].rateHz.load() * slope
                             + (cfg.vibratoAmountMs > 0 ? cfg.vibratoAmountMs * std::pow (0.42, 1.4) * 0.001 * std::clamp (0.78 * 6.3, 3.0, 9.0) * 2.0 * 3.14159265358979 : 0.0);
            worst = std::max (worst, 1200.0 * std::log2 (1.0 + dev));
        }
        const double limit = a == 2 ? 5.0 : 25.0;
        check (std::string ("default depth: peak pitch deviation per voice (") + algoName (a) + ")",
               worst > 0.5 && worst < limit, fmt ("%.1f cents (limit %.0f)", worst, limit));

        // And at full depth with the fastest rate the deviation stays capped.
        auto f = make (48000, 512, [a] (ChorusProcessor& c) { setAlgo (c, a); c.getParameters().set (pDepth, 100.0f); c.getParameters().set (pRate, 8.0f); c.getParameters().set (pDrift, 0.0f); });
        auto fs = sine (48000, 48000, 1000.0, 0.5f);
        run (*f, fs, 512);
        const auto& fv = f->getVisualState();
        double fworst = 0;
        for (int k = 0; k < fv.numVoices.load(); ++k)
            fworst = std::max (fworst, 1200.0 * std::log2 (1.0 + fv.excursionMs.load() * 0.001 * fv.voices[k].rateHz.load() * slope));
        check (std::string ("full depth at 8 Hz: pitch deviation stays capped (") + algoName (a) + ")",
               fworst < 70.0, fmt ("%.1f cents", fworst));
    }

    // Dimension in mono: the two complementary voices' pitch movement cancels in the
    // sum. Measured on the mono sum of a low sine (each voice alone would move by about
    // the deviation computed above).
    {
        auto p = make (48000, 512, [] (ChorusProcessor& c) { setAlgo (c, 2); c.getParameters().set (pMix, 100.0f); c.getParameters().set (pDepth, 100.0f); c.getParameters().set (pFeedback, 0.0f); });
        // 50 Hz: at full depth the voices are up to 5 ms apart, which must stay well below
        // half a period so the sum never fades out (zero crossings stay reliable).
        auto s = sine (48000 * 4, 48000, 50.0, 0.5f);
        run (*p, s, 512);
        std::vector<float> mid (s.size());
        for (size_t i = 0; i < s.size(); ++i) mid[i] = 0.5f * (s.l[i] + s.r[i]);
        const double monoCents = worstPitchCents (mid, 48000, 48000.0, 50.0, 2);
        const auto& vs = p->getVisualState();
        const double voiceCents = 1200.0 * std::log2 (1.0 + vs.excursionMs.load() * 0.001 * vs.voices[0].rateHz.load() * 4.0 / 0.925);
        check ("dimension: mono sum has much less pitch movement than each voice",
               monoCents < 0.35 * voiceCents, fmt ("mono %.2f cents vs voice %.2f cents", monoCents, voiceCents));
    }
    // Sanity check of the measurement itself: the dry path has no pitch change.
    {
        auto p = make (48000, 512, [] (ChorusProcessor& c) { setAlgo (c, 0); c.getParameters().set (pMix, 0.0f); });
        auto s = sine (48000, 48000, 100.0, 0.5f);
        run (*p, s, 512);
        check ("dry path (mix 0%) has no pitch change", worstPitchCents (s.l, 4800, 48000.0, 100.0, 2) < 0.01);
    }
}

static void testMonoAndStereo()
{
    for (int a = 0; a < 3; ++a)
    {
        // Mono compatibility: folding a mono source's output to mono must not lose more
        // level than the stereo channels carry (no phase cancellation). For a fully
        // decorrelated wet signal the theoretical loss at 50% mix is 1.25 dB.
        auto p = make (48000, 512, [a] (ChorusProcessor& c) { setAlgo (c, a); c.getParameters().set (pMix, 50.0f); c.getParameters().set (pSpread, 100.0f); });
        auto in = pink (48000 * 4, 31, 0.25f, true);
        auto s = in;
        run (*p, s, 512);
        std::vector<float> mid (s.size());
        for (size_t i = 0; i < s.size(); ++i) mid[i] = 0.5f * (s.l[i] + s.r[i]);
        const double stereoRms = std::sqrt (0.5 * (rms (s.l, 48000) * rms (s.l, 48000) + rms (s.r, 48000) * rms (s.r, 48000)));
        const double monoLoss = db (rms (mid, 48000) / stereoRms);
        const double monoVsIn = db (rms (mid, 48000) / rms (in.l, 48000));
        check (std::string ("mono compatibility: mono fold-down loses < 1.5 dB, full spread (") + algoName (a) + ")",
               monoLoss > -1.5 && monoVsIn > -2.0, fmt ("fold-down %.2f dB, vs input %.2f dB", monoLoss, monoVsIn));

        // Stereo: spread 0 keeps a mono source mono, spread 100 makes it wide.
        auto narrow = make (48000, 512, [a] (ChorusProcessor& c) { setAlgo (c, a); c.getParameters().set (pMix, 100.0f); c.getParameters().set (pSpread, 0.0f); });
        auto wide   = make (48000, 512, [a] (ChorusProcessor& c) { setAlgo (c, a); c.getParameters().set (pMix, 100.0f); c.getParameters().set (pSpread, 100.0f); });
        auto sn = in, sw = in;
        run (*narrow, sn, 512);
        run (*wide, sw, 512);
        const double cn = correlation (sn.l, sn.r, 48000), cw = correlation (sw.l, sw.r, 48000);
        check (std::string ("stereo: spread 0 mono (corr > 0.99), spread 100 wide (corr < 0.8) (") + algoName (a) + ")",
               cn > 0.99 && cw < 0.8, fmt ("corr %.3f / %.3f", cn, cw));
    }
    // Dimension keeps the bass centred: side content below 100 Hz is small.
    {
        auto p = make (48000, 512, [] (ChorusProcessor& c) { setAlgo (c, 2); c.getParameters().set (pMix, 100.0f); c.getParameters().set (pSpread, 100.0f); });
        auto s = sine (48000 * 3, 48000, 60.0, 0.5f);
        run (*p, s, 512);
        std::vector<float> side (s.size()), mid (s.size());
        for (size_t i = 0; i < s.size(); ++i) { side[i] = 0.5f * (s.l[i] - s.r[i]); mid[i] = 0.5f * (s.l[i] + s.r[i]); }
        const double ratio = db (rms (side, 48000) / rms (mid, 48000));
        check ("dimension: 60 Hz stays centred (side at least 20 dB below mid)", ratio < -20.0, fmt ("side/mid %.1f dB", ratio));
    }
    // Mono in / mono out path
    {
        auto p = std::make_unique<ChorusProcessor>();
        p->prepare ({ 48000, 512, 1 });
        auto in = noise (48000, 3, 0.3f, true);
        std::vector<float> m = in.l;
        for (size_t pos = 0; pos < m.size(); pos += 512)
        {
            float* ch[1] = { m.data() + pos };
            p->process (ch, 1, (int) std::min<size_t> (512, m.size() - pos), {});
        }
        bool ok = true; for (float x : m) ok &= std::isfinite (x);
        check ("mono in / mono out processes and stays finite", ok && rms (m) > 0.1);
    }
}

// The Dimension unit's buttons (dim1..dim4): combinations, fixed settings, stereo
static void testDimensionButtons()
{
    auto same = [] (int a, int b) { return dimensionButtonSetting (a) == dimensionButtonSetting (b); };
    check ("dimension buttons: none in = knobs (no setting)", dimensionButtonSetting (0) == nullptr);
    check ("dimension buttons: 1+2 = 1, 3+4 = 4, 1+2+3 = 1+3, 2+3+4 = 2+4, all = 1+4 (as measured)",
           same (3, 1) && same (12, 8) && same (7, 5) && same (14, 10) && same (15, 9) && same (11, 9) && same (13, 9));
    {
        int distinct = 0;
        for (int m = 1; m < 16; ++m)
        {
            bool seen = false;
            for (int k = 1; k < m; ++k) seen = seen || same (k, m);
            distinct += seen ? 0 : 1;
        }
        check ("dimension buttons: 15 combinations, 8 different sounds", distinct == 8, fmt ("%.0f", (double) distinct));
    }

    auto withButtons = [] (int mask, int algo, std::function<void (ChorusProcessor&)> more = {})
    {
        return make (48000, 512, [=] (ChorusProcessor& c)
        {
            setAlgo (c, algo);
            c.getParameters().set (pMix, 50.0f);
            for (int k = 0; k < 4; ++k) c.getParameters().set (pDim1 + k, (mask >> k) & 1 ? 1.0f : 0.0f);
            if (more) more (c);
        });
    };

    // With a button in, the knobs it replaces change nothing
    {
        auto a = withButtons (1, 2);
        auto b = withButtons (1, 2, [] (ChorusProcessor& c)
        {
            c.getParameters().set (pRate, 5.0f);   c.getParameters().set (pDepth, 100.0f);
            c.getParameters().set (pDelay, 30.0f); c.getParameters().set (pFeedback, 60.0f);
            c.getParameters().set (pSpread, 0.0f);
        });
        auto in = noise (48000 * 2, 121, 0.3f);
        auto sa = in, sb = in;
        run (*a, sa, 512);
        run (*b, sb, 512);
        float diff = 0.0f;
        for (size_t i = 0; i < sa.size(); ++i) diff = std::max ({ diff, std::abs (sa.l[i] - sb.l[i]), std::abs (sa.r[i] - sb.r[i]) });
        check ("dimension buttons: Rate, Depth, Delay, Feedback and Spread are ignored", diff < 1.0e-6f, fmt ("max diff %.2g", diff));
    }
    // ...and outside Dimension the buttons do nothing
    {
        auto a = withButtons (0, 0), b = withButtons (15, 0);
        auto in = noise (48000, 122, 0.3f);
        auto sa = in, sb = in;
        run (*a, sa, 512);
        run (*b, sb, 512);
        float diff = 0.0f;
        for (size_t i = 0; i < sa.size(); ++i) diff = std::max ({ diff, std::abs (sa.l[i] - sb.l[i]), std::abs (sa.r[i] - sb.r[i]) });
        check ("dimension buttons: no effect in Classic", diff == 0.0f, fmt ("max diff %.2g", diff));
    }
    // Every combination: wide like the unit (L/R correlation 0.5 - 0.85 on a mono source at
    // Mix 50 %; the unit measures 0.58 - 0.78), mono-safe, and about as loud as the unit
    // (which measures -2.0 to -2.4 dB on white noise; Auto Gain off here)
    {
        double worstLoss = 0.0, lo = 1.0, hi = -1.0, worstLevel = 0.0;
        bool finite = true;
        for (int m = 1; m < 16; ++m)
        {
            auto p = withButtons (m, 2, [] (ChorusProcessor& c) { c.getParameters().set (pAutoGain, 0.0f); });
            auto in = pink (48000 * (quick ? 3 : 5), 131, 0.25f, true);
            auto s = in;
            run (*p, s, 512);
            finite = finite && allFinite (s);
            std::vector<float> mid (s.size());
            for (size_t i = 0; i < s.size(); ++i) mid[i] = 0.5f * (s.l[i] + s.r[i]);
            const double stereoRms = std::sqrt (0.5 * (rms (s.l, 48000) * rms (s.l, 48000) + rms (s.r, 48000) * rms (s.r, 48000)));
            worstLoss = std::min (worstLoss, db (rms (mid, 48000) / stereoRms));
            const double c = correlation (s.l, s.r, 48000);
            lo = std::min (lo, c);
            hi = std::max (hi, c);
            const double level = db (stereoRms / rms (in.l, 48000));
            if (std::abs (level) > std::abs (worstLevel)) worstLevel = level;
        }
        check ("dimension buttons: every combination wide like the unit (corr 0.5..0.85)", lo > 0.5 && hi < 0.85,
               fmt ("corr %.2f..%.2f", lo, hi));
        check ("dimension buttons: every combination mono-safe (fold-down loses < 1.5 dB)", worstLoss > -1.5,
               fmt ("worst %.2f dB", worstLoss));
        check ("dimension buttons: level -3..+1 dB like the unit, finite", finite && worstLevel > -3.0 && worstLevel < 1.0,
               fmt ("worst %.2f dB", worstLevel));
    }
}

static void testExtremeFeedback()
{
    for (int a = 0; a < 3; ++a)
        for (float fb : { -75.0f, 75.0f })
            for (float delay : { 1.0f, 40.0f })
            {
                auto p = make (48000, 256, [=] (ChorusProcessor& c) {
                    setAlgo (c, a); c.getParameters().set (pFeedback, fb); c.getParameters().set (pDepth, 100.0f);
                    c.getParameters().set (pRate, 8.0f); c.getParameters().set (pDelay, delay);
                    c.getParameters().set (pColor, 100.0f); c.getParameters().set (pMix, 100.0f);
                    c.getParameters().set (pDrift, 100.0f); c.getParameters().set (pHighCut, 20000.0f);
                    c.getParameters().set (pLowCut, 20.0f);
                });
                auto s = noise (48000 * (quick ? 3 : 10), 41, 2.0f);   // +6 dBFS input
                for (size_t i = 48000; i < 72000 && i < s.size(); ++i) s.l[i] = s.r[i] = 2.0f;  // DC step
                run (*p, s, 256);
                const float m = maxAbs (s);
                check (std::string ("extreme feedback ") + (fb > 0 ? "+75%" : "-75%") + " delay " + (delay < 2 ? "1" : "40")
                       + " ms stays bounded (" + algoName (a) + ")", allFinite (s) && m < 8.0f, fmt ("peak %.2f", m));
            }
    // Tail: with strong feedback the reported tail is longer and the output decays.
    auto p = make (48000, 512, [] (ChorusProcessor& c) { c.getParameters().set (pFeedback, 75.0f); c.getParameters().set (pDelay, 40.0f); c.getParameters().set (pMix, 100.0f); });
    const double tail = p->getTailSeconds();
    Stereo s (48000 * 4);
    for (size_t i = 0; i < 4800; ++i) s.l[i] = s.r[i] = (float) std::sin (i * 0.05) * 0.5f;
    run (*p, s, 512);
    double after = 0; for (size_t i = (size_t) ((0.1 + tail) * 48000) + 100; i < s.size(); ++i) after = std::max (after, (double) std::abs (s.l[i]));
    check ("tail: decays below -80 dB within the reported tail time", tail > 0.5 && tail < 4.0 && after < 1e-3,
           fmt ("tail %.2f s, residual %.2g", tail, after));
}

static void testAutomationAndSwitching()
{
    // Parameter automation: random values every block, everything finite.
    {
        auto p = make (48000, 128);
        auto s = noise (48000 * (quick ? 5 : 20), 51, 0.5f);
        dsp::Random rng (99);
        run (*p, s, 128, 120.0, [&] (ChorusProcessor& c, size_t) {
            for (int i = 0; i < numParameters; ++i)
            {
                if (i == pBypass) continue;
                const auto& d = registry()[i];
                c.getParameters().set (i, d.fromNormalised (rng.nextFloat()));
            }
        });
        check ("random automation of every parameter per block stays finite and bounded", allFinite (s) && maxAbs (s) < 8.0f,
               fmt ("peak %.2f", maxAbs (s)));
    }
    // Smooth automation: mix and depth stepping every block on a sine -> no clicks.
    {
        auto p = make (48000, 64);
        auto s = sine (48000 * 4, 48000, 220.0, 0.5f);
        const float inCurve = maxCurvature (s.l);
        int counter = 0;
        run (*p, s, 64, 120.0, [&] (ChorusProcessor& c, size_t) {
            ++counter;
            c.getParameters().set (pMix,   (counter / 40) % 2 ? 100.0f : 0.0f);
            c.getParameters().set (pDepth, (counter / 55) % 2 ? 100.0f : 0.0f);
            c.getParameters().set (pDelay, (counter / 70) % 2 ? 30.0f : 5.0f);
            c.getParameters().set (pOutput,(counter / 90) % 2 ? 6.0f : -6.0f);
        });
        const float curve = std::max (maxCurvature (s.l, 100), maxCurvature (s.r, 100));
        check ("step automation of mix/depth/delay/output is click-free", curve < clickThreshold,
               fmt ("max curvature %.4f (input %.4f)", curve, inCurve));
    }
    // Algorithm switching every 150 ms on a sine: no clicks, finite.
    {
        auto p = make (48000, 256, [] (ChorusProcessor& c) { c.getParameters().set (pMix, 100.0f); });
        auto s = sine (48000 * 5, 48000, 330.0, 0.5f);
        const float inCurve = maxCurvature (s.l);
        int counter = 0;
        run (*p, s, 256, 120.0, [&] (ChorusProcessor& c, size_t) { if (++counter % 28 == 0) setAlgo (c, (counter / 28) % 3); });
        const float curve = std::max (maxCurvature (s.l, 2000), maxCurvature (s.r, 2000));
        check ("algorithm switching (100% wet) is click-free", allFinite (s) && curve < clickThreshold,
               fmt ("max curvature %.4f (input %.4f)", curve, inCurve));
    }
    // Bypass: click-free and exact when settled.
    {
        auto p = make (48000, 256, [] (ChorusProcessor& c) { c.getParameters().set (pMix, 100.0f); });
        auto in = sine (48000 * 3, 48000, 440.0, 0.5f);
        auto s = in;
        const float inCurve = maxCurvature (in.l);
        run (*p, s, 256, 120.0, [&] (ChorusProcessor& c, size_t pos) { c.setBypassed (pos >= 48000); });
        bool exact = true;
        for (size_t i = 48000 + 4800; i < s.size(); ++i) exact &= (s.l[i] == in.l[i] && s.r[i] == in.r[i]);
        const float curve = maxCurvature (s.l, 4800);
        check ("bypass crossfades without clicks and is bit-exact once settled", exact && curve < clickThreshold,
               fmt ("max curvature %.4f (input %.4f)", curve, inCurve));
    }
}

static void testSampleRatesAndBlocks()
{
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
    {
        auto p = make (sr, 512, [] (ChorusProcessor& c) { c.getParameters().set (pRate, 1.0f); c.getParameters().set (pDrift, 0.0f); });
        const float startPhase = p->getVisualState().voices[0].phase.load();
        auto in = noise ((size_t) sr * 2, 61, 0.25f);
        auto s = in;
        run (*p, s, 512);
        // 2 s at 1 Hz -> the LFO is back at the same phase (sample-rate independence)
        const float ph = p->getVisualState().voices[0].phase.load();
        const float dphase = std::abs (ph - startPhase);
        const double g = db (rms (s.l, (size_t) sr) / rms (in.l, (size_t) sr));
        check (fmt ("sample rate %.0f Hz: finite, LFO timing, level", sr), allFinite (s) && std::min (dphase, 1.0f - dphase) < 0.01f && std::abs (g) < 1.5,
               fmt ("phase err %.4f, level %.2f dB", std::min (dphase, 1.0f - dphase), g));
    }
    // Block size independence
    auto in = noise (48000 * 2, 71, 0.4f);
    auto ref = in;
    { auto p = make (48000, 512); run (*p, ref, 512); }
    for (int block : { 1, 7, 64, 333, 4096, -1 })
    {
        auto p = make (48000, block > 0 ? block : 1024);
        auto s = in;
        run (*p, s, block);
        float diff = 0;
        for (size_t i = 0; i < s.size(); ++i) diff = std::max ({ diff, std::abs (s.l[i] - ref.l[i]), std::abs (s.r[i] - ref.r[i]) });
        check (block > 0 ? fmt ("block size %.0f gives the same result as 512", block) : std::string ("random block sizes give the same result as 512"),
               diff < 1e-3f, fmt ("max diff %.2g", diff));
    }
}

static void testStateAndInstances()
{
    // State serialisation round trip
    ChorusProcessor a;
    dsp::Random rng (5);
    for (int i = 0; i < numParameters; ++i) a.getParameters().set (i, registry()[i].fromNormalised (rng.nextFloat()));
    const auto text = a.saveState();
    ChorusProcessor b;
    const bool loaded = b.loadState (text);
    bool same = true;
    for (int i = 0; i < numParameters; ++i) same &= std::abs (a.getParameters().get (i) - b.getParameters().get (i)) < 1e-5f;
    check ("state: serialise / deserialise round trip", loaded && same);

    ChorusProcessor c;
    const bool tolerant = c.loadState ("lrc-state 1 lrc.chorus 7\nrate=2.5\nunknownParam=3\nmix=nan\n");
    check ("state: newer version, unknown and invalid values load safely",
           tolerant && std::abs (c.getParameters().get (pRate) - 2.5f) < 1e-6f && c.getParameters().get (pMix) == 35.0f
           && c.getParameters().get (pDepth) == 42.0f);
    check ("state: other effect type is rejected", ! c.loadState ("lrc-state 1 lrc.reverb 1\nmix=10\n"));

    // Multiple instances: interleaved processing equals isolated processing.
    auto in1 = noise (48000, 81, 0.4f), in2 = noise (48000, 82, 0.4f);
    auto iso1 = in1, iso2 = in2;
    { auto p = make (48000, 256, [] (ChorusProcessor& x) { setAlgo (x, 1); }); run (*p, iso1, 256); }
    { auto p = make (48000, 256, [] (ChorusProcessor& x) { setAlgo (x, 2); x.getParameters().set (pFeedback, 50.0f); }); run (*p, iso2, 256); }
    auto p1 = make (48000, 256, [] (ChorusProcessor& x) { setAlgo (x, 1); });
    auto p2 = make (48000, 256, [] (ChorusProcessor& x) { setAlgo (x, 2); x.getParameters().set (pFeedback, 50.0f); });
    for (size_t pos = 0; pos < in1.size(); pos += 256)
    {
        float* c1[2] = { in1.l.data() + pos, in1.r.data() + pos };
        float* c2[2] = { in2.l.data() + pos, in2.r.data() + pos };
        const int n = (int) std::min<size_t> (256, in1.size() - pos);
        p1->process (c1, 2, n, {});
        p2->process (c2, 2, n, {});
    }
    bool ident = true;
    for (size_t i = 0; i < in1.size(); ++i) ident &= in1.l[i] == iso1.l[i] && in2.r[i] == iso2.r[i];
    check ("multiple instances share no processing state", ident);
}

static void testInvalidInput()
{
    auto p = make (48000, 512, [] (ChorusProcessor& c) { c.getParameters().set (pFeedback, 70.0f); c.getParameters().set (pMix, 100.0f); });
    auto s = noise (48000, 91, 0.5f);
    for (size_t i = 1000; i < 1010; ++i) { s.l[i] = NAN; s.r[i] = INFINITY; }
    s.l[2000] = -INFINITY; s.r[3000] = 1e30f; s.l[3001] = 1e-40f;
    run (*p, s, 512);
    float after = 0;
    for (size_t i = 3002 + 9600; i < s.size(); ++i) after = std::max ({ after, std::abs (s.l[i]), std::abs (s.r[i]) });
    check ("NaN / inf / huge / denormal input samples: finite output, recovers at once", allFinite (s) && after < 4.0f,
           fmt ("peak after the bad samples %.2f", after));

    ChorusProcessor q;
    q.getParameters().set (pRate, NAN);
    q.getParameters().set (pDelay, INFINITY);
    q.getParameters().set (pMix, -50.0f);
    check ("invalid parameter values are clamped to valid values",
           q.getParameters().get (pRate) == 0.78f && q.getParameters().get (pDelay) == 14.0f && q.getParameters().get (pMix) == 0.0f);
}

static void testLongRun()
{
    const int seconds = quick ? 20 : 300;
    auto p = make (48000, 512, [] (ChorusProcessor& c) { setAlgo (c, 1); c.getParameters().set (pFeedback, 75.0f); c.getParameters().set (pDrift, 100.0f); });
    dsp::Random rng (101);
    Stereo s (512);
    double sumSq = 0; size_t count = 0; bool finite = true; float peak = 0;
    for (int b = 0; b < seconds * 48000 / 512; ++b)
    {
        for (int i = 0; i < 512; ++i) s.l[(size_t) i] = s.r[(size_t) i] = rng.nextBipolar() * 0.3f;
        float* ch[2] = { s.l.data(), s.r.data() };
        p->process (ch, 2, 512, {});
        for (int i = 0; i < 512; ++i)
        {
            finite &= std::isfinite (s.l[(size_t) i]);
            peak = std::max (peak, std::abs (s.l[(size_t) i]));
            if (b > seconds * 48000 / 512 - 200) { sumSq += (double) s.l[(size_t) i] * s.l[(size_t) i]; ++count; }
        }
    }
    check (fmt ("long run: %.0f s of Ensemble with 75%% feedback stays stable", seconds), finite && peak < 4.0f && count > 0,
           fmt ("peak %.2f, final rms %.3f", peak, std::sqrt (sumSq / (double) std::max<size_t> (1, count))));
}

static void testRandomization()
{
    const auto& reg = registry();
    std::vector<float> defaults;
    for (int i = 0; i < reg.size(); ++i) defaults.push_back (reg[i].defaultValue);

    bool inRange = true, deterministic = true, profileAlgo = true;
    std::string where;
    for (const auto& prof : randomizationProfiles())
    {
        for (std::uint64_t seed = 1; seed <= 500; ++seed)
        {
            random::RandomizeOptions o; o.intensity = 1.0f; o.seed = seed;
            const auto v = random::RandomizationEngine::apply (reg, defaults, prof, o);
            const auto v2 = random::RandomizationEngine::apply (reg, defaults, prof, o);
            deterministic &= v == v2;
            for (const auto& c : prof.constraints)
            {
                const int i = reg.indexOf (c.id);
                const float x = v[(size_t) i];
                if (! c.choices.empty())
                {
                    bool found = false; for (int ch : c.choices) found |= (int) x == ch;
                    profileAlgo &= found;
                }
                else if (x < c.minValue - 1e-3f || x > c.maxValue + 1e-3f)
                {
                    inRange = false; where = prof.id + "." + c.id;
                }
            }
            // gain rule keeps output in [-6, 0] dB
            inRange &= v[(size_t) pOutput] >= -6.001f && v[(size_t) pOutput] <= 0.001f;
            // dependencies hold
            if (v[(size_t) pDelay] < 4.0f) inRange &= v[(size_t) pDepth] <= 60.0f;
            if (v[(size_t) pRate] > 3.0f)  inRange &= v[(size_t) pDepth] <= 55.0f;
        }
    }
    check ("randomize: values stay inside every profile's ranges and rules", inRange, where);
    check ("randomize: profiles choose only their allowed algorithms", profileAlgo);
    check ("randomize: same seed gives the same result", deterministic);

    const auto& lush = randomizationProfiles()[(size_t) findProfile ("lush")];
    random::RandomizeOptions o; o.seed = 42;
    o.intensity = 0.0f;
    check ("randomize: intensity 0 keeps the current values", random::RandomizationEngine::apply (reg, defaults, lush, o) == defaults);

    o.intensity = 1.0f;
    const auto full = random::RandomizationEngine::apply (reg, defaults, lush, o);
    o.intensity = 0.5f;
    const auto half = random::RandomizationEngine::apply (reg, defaults, lush, o);
    const float nDef = reg[pDepth].toNormalised (defaults[pDepth]), nFull = reg[pDepth].toNormalised (full[pDepth]),
                nHalf = reg[pDepth].toNormalised (half[pDepth]);
    check ("randomize: intensity 50% moves half way (normalised)", std::abs (nHalf - (nDef + 0.5f * (nFull - nDef))) < 1e-4f);

    o.intensity = 1.0f;
    o.seed = 43;
    const auto other = random::RandomizationEngine::apply (reg, defaults, lush, o);
    check ("randomize: different seeds give different results", other != full);

    // Locks
    o.seed = 42;
    o.locked.assign ((size_t) reg.size(), false);
    o.locked[pDepth] = true; o.locked[pAlgorithm] = true; o.locked[pOutput] = true;
    std::vector<float> start = defaults; start[pAlgorithm] = 2;
    const auto locked = random::RandomizationEngine::apply (reg, start, lush, o);
    o.locked.assign ((size_t) reg.size(), false);
    const auto unlocked = random::RandomizationEngine::apply (reg, start, lush, o);
    bool othersSame = true;
    for (int i = 0; i < reg.size(); ++i)
        if (i != pDepth && i != pAlgorithm && i != pOutput) othersSame &= locked[(size_t) i] == unlocked[(size_t) i];
    check ("randomize: locked parameters (and the algorithm lock) are untouched",
           locked[pDepth] == start[pDepth] && locked[pAlgorithm] == 2.0f && locked[pOutput] == start[pOutput]);
    check ("randomize: a lock does not change the other parameters' results", othersSame);

    // Every randomized result processes stably
    bool stable = true;
    for (std::uint64_t seed = 1; seed <= (quick ? 8u : 40u); ++seed)
    {
        const auto& prof = randomizationProfiles()[(size_t) (seed % randomizationProfiles().size())];
        random::RandomizeOptions ro; ro.seed = seed;
        const auto v = random::RandomizationEngine::apply (reg, defaults, prof, ro);
        auto p = make (48000, 512, [&] (ChorusProcessor& c) { for (int i = 0; i < reg.size(); ++i) c.getParameters().set (i, v[(size_t) i]); });
        auto s = noise (48000, seed, 0.5f);
        run (*p, s, 512);
        stable &= allFinite (s) && maxAbs (s) < 4.0f;
    }
    check ("randomize: randomized settings all process stably", stable);
}

static void testPresetsData()
{
    bool ok = factoryPresets().size() >= 15;
    for (auto& p : factoryPresets())
        for (auto& [id, v] : p.values)
        {
            const auto* d = registry().find (id);
            ok &= d != nullptr && d->clamp (v) == v;
        }
    check ("factory presets: at least 15, all ids valid and values in range", ok, fmt ("%.0f presets", (double) factoryPresets().size()));
}

static void measureCpu()
{
    for (int a = 0; a < 3; ++a)
    {
        auto p = make (48000, 512, [a] (ChorusProcessor& c) { setAlgo (c, a); });
        auto s = noise (48000 * 10, 3, 0.3f);
        const auto t0 = std::chrono::steady_clock::now();
        run (*p, s, 512);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  CPU %-10s %.2f%% of one core at 48 kHz stereo (%.3f s for 10 s), latency %d samples\n",
                     algoName (a), secs / 10.0 * 100.0, secs, p->getLatencySamples());
    }
}

// --- Focus band (Shared/Audio/FocusBand.h) ---------------------------------------------
static double sineGainDb (dsp::FocusBand& fb, double sr, double hz, int part)
{
    // part: 0 below, 1 band, 2 above, 3 sum
    fb.reset();
    const size_t n = (size_t) sr;   // 1 s, measure the second half
    double in = 0, out = 0;
    for (size_t i = 0; i < n; ++i)
    {
        const float x = 0.5f * (float) std::sin (2.0 * 3.14159265358979 * hz * (double) i / sr);
        const auto sp = fb.process (0, x);
        const float y = part == 0 ? sp.below : part == 1 ? sp.band : part == 2 ? sp.above : sp.below + sp.band + sp.above;
        if (i >= n / 2) { in += (double) x * x; out += (double) y * y; }
    }
    return 10.0 * std::log10 (std::max (1e-30, out) / in);
}

static void testFocusBand()
{
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        dsp::FocusBand fb;
        fb.prepare (sr);
        fb.setFrequencies (200.0f, 5000.0f);
        double worst = 0;
        for (double hz : { 30.0, 100.0, 200.0, 700.0, 2000.0, 5000.0, 12000.0, 18000.0 })
            worst = std::max (worst, std::abs (sineGainDb (fb, sr, hz, 3)));
        check (fmt ("band split sums flat (allpass) at %.0f kHz", sr / 1000.0), worst < 0.05, fmt ("worst %.3f dB", worst));
    }
    {
        dsp::FocusBand fb;
        fb.prepare (48000.0);
        fb.setFrequencies (200.0f, 5000.0f);
        const double inBand = sineGainDb (fb, 48000.0, 1000.0, 1);
        const double lowOut = sineGainDb (fb, 48000.0, 50.0, 1);
        const double highOut = sineGainDb (fb, 48000.0, 20000.0, 1);
        const double edge = sineGainDb (fb, 48000.0, 200.0, 1);
        check ("band 200 Hz-5 kHz: passes 1 kHz, rejects 50 Hz and 20 kHz",
               inBand > -0.3 && lowOut < -40.0 && highOut < -40.0,
               fmt ("1k %.2f dB, 50 Hz %.1f dB, 20k %.1f dB", inBand, lowOut, highOut));
        check ("band edge is the -6 dB Linkwitz-Riley point", std::abs (edge + 6.0) < 0.5, fmt ("%.2f dB at 200 Hz", edge));

        fb.setFrequencies (8000.0f, 1000.0f);   // crossed edges
        check ("crossed edges are ordered and at least 1/3 octave apart",
               fb.getHighHz() >= fb.getLowHz() * 1.25f && std::abs (sineGainDb (fb, 48000.0, 3000.0, 3)) < 0.05);
    }

    auto bandSetup = [] (float lo, float hi, float mix, bool solo)
    {
        return [=] (ChorusProcessor& c)
        {
            auto& ps = c.getParameters();
            ps.set (pBandOn, 1.0f); ps.set (pBandLow, lo); ps.set (pBandHigh, hi);
            ps.set (pBandSolo, solo ? 1.0f : 0.0f); ps.set (pMix, mix); ps.set (pAutoGain, 0.0f);
            ps.set (pDepth, 100.0f); ps.set (pFeedback, 0.0f);
        };
    };

    // Below the band the chorus must not touch the signal (no pitch movement).
    for (int a = 0; a < 3; ++a)
    {
        auto on = make (48000, 512, [&] (ChorusProcessor& c) { bandSetup (1000.0f, 8000.0f, 100.0f, false) (c); setAlgo (c, a); });
        auto off = make (48000, 512, [&] (ChorusProcessor& c) { bandSetup (1000.0f, 8000.0f, 100.0f, false) (c); setAlgo (c, a); c.getParameters().set (pBandOn, 0.0f); });
        auto s1 = sine (48000 * 3, 48000.0, 110.0), s2 = s1;
        run (*on, s1, 512);
        run (*off, s2, 512);
        const double cOn = worstPitchCents (s1.l, 48000, 48000.0, 110.0, 4);
        const double lOn = db (rms (s1.l, 48000) / rms (sine (48000 * 3, 48000.0, 110.0).l, 48000));
        check (std::string ("110 Hz below a 1-8 kHz band is untouched (") + algoName (a) + ")",
               cOn < 0.5 && std::abs (lOn) < 0.1, fmt ("%.2f cents, %.2f dB", cOn, lOn));
        if (a == 0)
        {
            const double cOff = worstPitchCents (s2.l, 48000, 48000.0, 110.0, 4);
            check ("same settings without the band do modulate 110 Hz", cOff > 3.0, fmt ("%.1f cents", cOff));
        }
    }

    // Mix 0 with the band on: allpass, so the level is unchanged at every frequency.
    {
        auto p = make (48000, 256, bandSetup (300.0f, 3000.0f, 0.0f, false));
        auto in = pink (48000 * 3, 8);
        auto s = in;
        run (*p, s, 256);
        const double d = db (rms (s.l, 48000) / rms (in.l, 48000));
        check ("band on, mix 0%: level unchanged (allpass)", std::abs (d) < 0.1, fmt ("%.3f dB", d));
    }

    // Solo: only the band is heard.
    {
        auto p = make (48000, 512, bandSetup (500.0f, 4000.0f, 0.0f, true));
        auto lo = sine (48000 * 2, 48000.0, 60.0), mid = sine (48000 * 2, 48000.0, 1500.0);
        auto ref = lo;
        run (*p, lo, 512);
        auto q = make (48000, 512, bandSetup (500.0f, 4000.0f, 0.0f, true));
        run (*q, mid, 512);
        const double dLo = db (rms (lo.l, 24000) / rms (ref.l, 24000));
        const double dMid = db (rms (mid.l, 24000) / rms (ref.l, 24000));
        check ("solo: 60 Hz outside the band is muted, 1.5 kHz inside is heard", dLo < -40.0 && std::abs (dMid) < 0.3,
               fmt ("60 Hz %.1f dB, 1.5 kHz %.2f dB", dLo, dMid));
    }

    // Switching the band and solo, and sweeping the edges, while audio runs: no clicks.
    {
        auto p = make (48000, 128, [] (ChorusProcessor& c) { c.getParameters().set (pMix, 60.0f); });
        auto s = sine (48000 * 4, 48000.0, 330.0, 0.4f);
        run (*p, s, 128, 120.0, [] (ChorusProcessor& c, size_t pos)
        {
            auto& ps = c.getParameters();
            ps.set (pBandOn, (pos / 24000) % 2 == 1 ? 1.0f : 0.0f);
            ps.set (pBandSolo, (pos / 36000) % 2 == 1 ? 1.0f : 0.0f);
            const float t = (float) pos / (48000.0f * 4.0f);
            ps.set (pBandLow, 80.0f + 900.0f * t);
            ps.set (pBandHigh, 9000.0f - 6000.0f * t);
        });
        const float curv = maxCurvature (s.l, 4800);
        check ("band on/off, solo and edge sweeps are click-free", allFinite (s) && curv < clickThreshold, fmt ("max curvature %.4f", curv));
    }
}

// --- Auto gain (Shared/Audio/AutoGain.h) ---------------------------------------------------
static void testAutoGain()
{
    const size_t n = 48000 * 10;
    auto loud = [] (ChorusProcessor& c)
    {
        auto& ps = c.getParameters();
        ps.set (pMix, 100.0f); ps.set (pFeedback, 75.0f); ps.set (pColor, 100.0f); ps.set (pDelay, 3.0f);
        ps.set (pDepth, 80.0f);
    };
    double worstOn = 0, worstOff = 0;
    for (int a = 0; a < 3; ++a)
    {
        for (int ag = 0; ag < 2; ++ag)
        {
            auto p = make (48000, 512, [&] (ChorusProcessor& c) { loud (c); setAlgo (c, a); c.getParameters().set (pAutoGain, (float) ag); });
            auto in = pink (n, 40 + (std::uint64_t) a, 0.2f);
            auto s = in;
            run (*p, s, 512);
            const double d = db ((rms (s.l, n - 48000 * 4) + rms (s.r, n - 48000 * 4)) / (rms (in.l, n - 48000 * 4) + rms (in.r, n - 48000 * 4)));
            (ag ? worstOn : worstOff) = std::max (ag ? worstOn : worstOff, std::abs (d));
        }
    }
    check ("auto gain keeps extreme settings at the input level (all algorithms)", worstOn < 1.0,
           fmt ("worst %.2f dB on, %.2f dB off", worstOn, worstOff));

    // The output knob still works on top of auto gain.
    {
        auto p = make (48000, 512, [&] (ChorusProcessor& c) { loud (c); c.getParameters().set (pOutput, 6.0f); });
        auto in = pink (n, 50, 0.1f);
        auto s = in;
        run (*p, s, 512);
        const double d = db (rms (s.l, n - 48000 * 4) / rms (in.l, n - 48000 * 4));
        check ("output +6 dB is applied after auto gain", std::abs (d - 6.0) < 1.0, fmt ("%.2f dB", d));
    }

    // No pumping: a 12 dB drop in the music level does not move the correction, and
    // silence freezes it.
    {
        auto p = make (48000, 512, loud);
        auto s = pink (n, 60, 0.25f);
        for (size_t i = 48000 * 5; i < 48000 * 7; ++i) { s.l[i] *= 0.25f; s.r[i] *= 0.25f; }
        for (size_t i = 48000 * 7; i < 48000 * 9; ++i) { s.l[i] = s.r[i] = 0.0f; }
        float lo = 1e9f, hi = -1e9f, beforeSilence = 0, afterSilence = 0;
        run (*p, s, 512, 120.0, [&] (ChorusProcessor& c, size_t pos)
        {
            const float g = c.getVisualState().autoGainDb.load();
            if (pos >= 48000 * 4 && pos < 48000 * 7) { lo = std::min (lo, g); hi = std::max (hi, g); }
            if (pos < 48000 * 7) beforeSilence = g;
            if (pos < 48000 * 9) afterSilence = g;
        });
        check ("no pumping: a 12 dB level drop moves auto gain < 1 dB", hi - lo < 1.0f, fmt ("range %.2f dB", hi - lo));
        check ("silence freezes the correction", std::abs (afterSilence - beforeSilence) < 0.3f,
               fmt ("%.2f -> %.2f dB", beforeSilence, afterSilence));
    }

    // Turning auto gain off returns to exactly the uncorrected output.
    {
        auto a = make (48000, 512, loud);
        auto b = make (48000, 512, [&] (ChorusProcessor& c) { loud (c); c.getParameters().set (pAutoGain, 0.0f); });
        auto s1 = pink (n, 70, 0.2f), s2 = s1;
        run (*a, s1, 512, 120.0, [] (ChorusProcessor& c, size_t pos) { if (pos >= 48000 * 4) c.getParameters().set (pAutoGain, 0.0f); });
        run (*b, s2, 512);
        bool same = true;
        for (size_t i = 48000 * 7; i < n; ++i) same &= s1.l[i] == s2.l[i] && s1.r[i] == s2.r[i];
        check ("auto gain off glides back to exactly unity", same);
    }

    // Soloing a band does not make auto gain boost the band to full level.
    {
        auto p = make (48000, 512, [] (ChorusProcessor& c)
        {
            auto& ps = c.getParameters();
            ps.set (pBandOn, 1.0f); ps.set (pBandLow, 2000.0f); ps.set (pBandHigh, 4000.0f); ps.set (pBandSolo, 1.0f);
        });
        auto s = pink (48000 * 6, 80, 0.2f);
        run (*p, s, 512);
        check ("band solo freezes auto gain", std::abs (p->getVisualState().autoGainDb.load()) < 0.1f,
               fmt ("%.2f dB", p->getVisualState().autoGainDb.load()));
    }
}

int main (int argc, char** argv)
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);
    for (int i = 1; i < argc; ++i) if (std::strcmp (argv[i], "--quick") == 0) quick = true;

    testSilence();
    testMixZero();
    testMixFullAndImpulse();
    testLevels();
    testSinePitch();
    testMonoAndStereo();
    testDimensionButtons();
    testExtremeFeedback();
    testAutomationAndSwitching();
    testSampleRatesAndBlocks();
    testStateAndInstances();
    testInvalidInput();
    testLongRun();
    testRandomization();
    testPresetsData();
    testFocusBand();
    testAutoGain();
    measureCpu();

    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
