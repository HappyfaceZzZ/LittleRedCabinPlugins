// Delay DSP tests. Plain C++ against the EffectModule (no JUCE, no plugin wrapper),
// so they test exactly the code a FLORA host would run.
//
// Usage: DelayDspTest [--quick]

#include "Effects/Delay/DelayProcessor.h"
#include "Effects/Delay/DelayRandomizer.h"
#include "Effects/Delay/DelayPresets.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <vector>

using namespace lrc;
using namespace lrc::delay;

namespace
{
    int failures = 0, checks = 0;
    bool quick = false;

    void check (const std::string& name, bool ok, const std::string& detail = {})
    {
        ++checks;
        std::printf ("%-72s %s%s%s\n", name.c_str(), ok ? "OK" : "FAIL",
                     detail.empty() ? "" : "  ", detail.c_str());
        if (! ok) ++failures;
    }

    std::string fmt (const char* f, double a, double b = 0, double c = 0)
    {
        char buf[200];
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

    Stereo pink (size_t n, std::uint64_t seed, float amp = 0.25f)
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
        return s;
    }

    Stereo sine (size_t n, double sr, double hz, float amp = 0.5f)
    {
        Stereo s (n);
        for (size_t i = 0; i < n; ++i)
            s.l[i] = s.r[i] = amp * (float) std::sin (2.0 * 3.14159265358979 * hz * (double) i / sr);
        return s;
    }

    // Largest second difference: a click shows up as a spike of about the step's size.
    float maxCurvature (const std::vector<float>& x, size_t from = 2)
    {
        float m = 0;
        for (size_t i = std::max<size_t> (2, from); i < x.size(); ++i)
            m = std::max (m, std::abs (x[i] - 2.0f * x[i - 1] + x[i - 2]));
        return m;
    }

    double rms (const std::vector<float>& x, size_t from = 0, size_t to = SIZE_MAX)
    {
        double s = 0; size_t n = 0;
        for (size_t i = from; i < std::min (to, x.size()); ++i) { s += (double) x[i] * x[i]; ++n; }
        return n ? std::sqrt (s / (double) n) : 0.0;
    }
    double db (double ratio) { return 20.0 * std::log10 (std::max (1e-12, ratio)); }

    bool allFinite (const Stereo& s)
    {
        for (size_t i = 0; i < s.size(); ++i)
            if (! std::isfinite (s.l[i]) || ! std::isfinite (s.r[i])) return false;
        return true;
    }
    float maxAbs (const Stereo& s, size_t from = 0)
    {
        float m = 0;
        for (size_t i = from; i < s.size(); ++i) m = std::max ({ m, std::abs (s.l[i]), std::abs (s.r[i]) });
        return m;
    }

    using Setup = std::function<void (DelayProcessor&)>;

    void set (DelayProcessor& p, int index, float v) { p.getParameters().set (index, v); }
    void setAlgo (DelayProcessor& p, int a) { set (p, pAlgorithm, (float) a); }
    const char* algoName (int a) { return a == 0 ? "Tape" : a == 1 ? "Digital" : "Diffuse"; }

    // 100 % wet, no auto gain, neutral loop (no tone, cuts open, no drive, no mod): the
    // repeats are exact copies (Digital).
    void neutral (DelayProcessor& p)
    {
        set (p, pMix, 100.0f); set (p, pAutoGain, 0.0f); set (p, pTone, 0.0f); set (p, pLowCut, 20.0f);
        set (p, pHighCut, 20000.0f); set (p, pDrive, 0.0f); set (p, pMod, 0.0f); set (p, pWidth, 50.0f);
    }

    std::unique_ptr<DelayProcessor> make (double sr, int block, const Setup& setup = {})
    {
        auto p = std::make_unique<DelayProcessor>();
        if (setup) setup (*p);
        p->prepare ({ sr, block, 2 });   // prepare/reset after setting params: smoothers start at target
        return p;
    }

    // Processes the whole buffer in blocks of `block` (or random sizes if block <= 0).
    void run (DelayProcessor& p, Stereo& s, int block, double bpm = 120.0,
              const std::function<void (DelayProcessor&, size_t)>& perBlock = {})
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

    size_t onset (const std::vector<float>& x, size_t from = 0, float threshold = 1.0e-6f)
    {
        for (size_t i = from; i < x.size(); ++i) if (std::abs (x[i]) > threshold) return i;
        return SIZE_MAX;
    }
    size_t peakIndex (const std::vector<float>& x, size_t from, size_t to)
    {
        size_t best = from;
        for (size_t i = from; i < std::min (to, x.size()); ++i) if (std::abs (x[i]) > std::abs (x[best])) best = i;
        return best;
    }

    // A discontinuity of -40 dBFS or more counts as a click.
    constexpr float clickThreshold = 0.01f;
}

// ---------------------------------------------------------------------------------------

static void testSilence()
{
    for (int a = 0; a < 3; ++a)
    {
        auto p = make (48000, 512, [a] (DelayProcessor& d) { setAlgo (d, a); set (d, pFeedback, 90.0f); set (d, pDrive, 100.0f); });
        Stereo s (48000 * 2);
        run (*p, s, 512);
        check (std::string ("silence in -> exact silence out (") + algoName (a) + ")", maxAbs (s) == 0.0f);
    }
}

static void testMixZero()
{
    for (int a = 0; a < 3; ++a)
    {
        auto p = make (48000, 256, [a] (DelayProcessor& d)
        {
            setAlgo (d, a); set (d, pMix, 0.0f); set (d, pFeedback, 100.0f); set (d, pDrive, 100.0f);
            set (d, pMod, 100.0f); set (d, pWidth, 100.0f); set (d, pTone, -100.0f); set (d, pDuck, 100.0f);
            set (d, pOffset, -50.0f); set (d, pDiffusion, 100.0f);
            set (d, pLofi, 100.0f); set (d, pShift, 12.0f); set (d, pMsMode, 2.0f);
        });
        auto in = noise (48000 * 2, 11, 0.5f);
        auto s = in;
        run (*p, s, 256);
        bool same = true;
        for (size_t i = 0; i < s.size(); ++i) same &= s.l[i] == in.l[i] && s.r[i] == in.r[i];
        check (std::string ("mix 0% with extreme settings is bit-identical to the input (") + algoName (a) + ")", same);
    }
    // Automated back to 0 % (and freeze toggled meanwhile)
    auto p = make (48000, 256);
    auto in = noise (48000 * 4, 12, 0.4f);
    auto s = in;
    run (*p, s, 256, 120.0, [] (DelayProcessor& d, size_t pos)
    {
        set (d, pMix, pos < 48000 * 2 ? 70.0f : 0.0f);
        set (d, pFreeze, pos > 48000 && pos < 48000 * 3 ? 1.0f : 0.0f);
    });
    bool same = true;
    for (size_t i = 48000 * 3; i < s.size(); ++i) same &= s.l[i] == in.l[i] && s.r[i] == in.r[i];
    check ("mix automated back to 0% returns to bit-exact dry", same);
}

// Echo times from impulse responses: exact to the sample for the crossfading heads
// (Digital, Diffuse), the peak within a sample for the tape head.
static void testEchoTimes()
{
    bool digitalExact = true, diffuseExact = true, tapeClose = true, repeatsExact = true;
    std::string worst;
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (float ms : { 10.0f, 47.3f, 375.0f, 1234.5f, 2000.0f })
            for (int a = 0; a < 3; ++a)
            {
                if (quick && sr > 100000.0 && ms > 1000.0f) continue;
                auto p = make (sr, 512, [&] (DelayProcessor& d) { neutral (d); setAlgo (d, a); set (d, pTime, ms); set (d, pFeedback, 50.0f); set (d, pDiffusion, 0.0f); });
                const size_t D = (size_t) std::llround (ms * 0.001 * sr);
                Stereo s (D * 3 + 64);
                s.l[0] = s.r[0] = 0.5f;
                run (*p, s, 512);
                if (a == 0)
                {
                    const size_t pk = peakIndex (s.l, D / 2, D + D / 2);
                    const double exactD = ms * 0.001 * sr;
                    if (std::abs ((double) pk - exactD) > 1.0) { tapeClose = false; worst = fmt ("tape %.0f Hz %.1f ms: peak at %.0f", sr, ms, (double) pk); }
                }
                else
                {
                    const size_t on = onset (s.l, 1);
                    const bool ok = on == D && onset (s.r, 1) == D;
                    if (a == 1) digitalExact &= ok; else diffuseExact &= ok;
                    if (! ok) worst = std::string (algoName (a)) + fmt (": onset %.0f, expected %.0f", (double) on, (double) D) + fmt (" at %.0f Hz %.1f ms", sr, ms);
                    if (a == 1)
                    {
                        // Digital, neutral loop: the repeats are exact copies times the loop gain.
                        const float g = 0.5f * DelayProcessor::maxLoopGain;
                        repeatsExact &= s.l[D] == 0.5f && std::abs (s.l[2 * D] - 0.5f * g) < 1e-6f && std::abs (s.l[3 * D] - 0.5f * g * g) < 1e-6f;
                        float between = 0;
                        for (size_t i = D + 1; i < 2 * D; ++i) between = std::max (between, std::abs (s.l[i]));
                        repeatsExact &= between == 0.0f;
                    }
                }
            }
    check ("Digital: first repeat exactly at the set time (44.1-192 kHz, 10 ms-2 s)", digitalExact, worst);
    check ("Diffuse: first repeat exactly at the set time (44.1-192 kHz, 10 ms-2 s)", diffuseExact, worst);
    check ("Tape: repeat peak within 1 sample of the set time (44.1-192 kHz)", tapeClose, worst);
    check ("Digital, neutral loop: repeats are exact copies x loop gain, silence between", repeatsExact);

    // Offset: the right side is later by the offset (and the left by a negative one).
    {
        auto p = make (48000, 512, [] (DelayProcessor& d) { neutral (d); setAlgo (d, 1); set (d, pTime, 200.0f); set (d, pOffset, 12.5f); set (d, pFeedback, 0.0f); });
        Stereo s (48000);
        s.l[0] = s.r[0] = 0.5f;
        run (*p, s, 512);
        check ("offset +12.5 ms: left at 200 ms, right at 212.5 ms", onset (s.l, 1) == 9600 && onset (s.r, 1) == 10200,
               fmt ("left %.0f, right %.0f", (double) onset (s.l, 1), (double) onset (s.r, 1)));
    }
}

static void testSync()
{
    bool exact = true;
    std::string worst;
    int cases = 0;
    for (double sr : { 44100.0, 48000.0, 96000.0 })
        for (double bpm : { 60.0, 97.3, 120.0, 174.0 })
            for (int dv = 0; dv < numDivisions; ++dv)
            {
                const double ms = divisions[dv].quarters * 60000.0 / bpm;
                if (ms > maxTimeMs) continue;
                if (quick && dv % 3 != 0) continue;
                auto p = make (sr, 512, [&] (DelayProcessor& d) { neutral (d); setAlgo (d, 1); set (d, pSync, 1.0f); set (d, pDivision, (float) dv); set (d, pFeedback, 0.0f); });
                const size_t D = (size_t) std::llround (ms * 0.001 * sr);
                Stereo s (D + 600);
                s.l[0] = s.r[0] = 0.5f;
                Stereo warm (512);
                run (*p, warm, 512, bpm);   // the tempo arrives with the first block
                p->reset();
                run (*p, s, 512, bpm);
                ++cases;
                if (onset (s.l, 1) != D) { exact = false; worst = fmt ("%.1f bpm, division %.0f: got %.0f", bpm, dv, (double) onset (s.l, 1)); }
            }
    check (fmt ("sync: repeat exactly on the beat division (%.0f tempo/division/rate cases)", cases), exact, worst);

    // Tempo change while synced: the time follows (and settles exactly).
    auto p = make (48000, 512, [] (DelayProcessor& d) { neutral (d); setAlgo (d, 1); set (d, pSync, 1.0f); set (d, pDivision, 8.0f); });
    Stereo s (48000);
    run (*p, s, 512, 100.0);
    const float t1 = p->getVisualState().timeMsL.load();
    run (*p, s, 512, 150.0);
    const float t2 = p->getVisualState().timeMsL.load();
    check ("tempo change while synced: 1/4 at 100 -> 150 bpm moves 600 -> 400 ms", std::abs (t1 - 600.0f) < 0.05f && std::abs (t2 - 400.0f) < 0.05f,
           fmt ("%.2f -> %.2f ms", t1, t2));
}

static void testWidth()
{
    auto impulse = [] (float width, float& l1, float& r1, float& l2, float& r2)
    {
        auto p = make (48000, 512, [=] (DelayProcessor& d) { neutral (d); setAlgo (d, 1); set (d, pTime, 100.0f); set (d, pFeedback, 80.0f); set (d, pWidth, width); });
        Stereo s (48000);
        s.l[0] = 0.5f;   // left-only impulse
        run (*p, s, 512);
        l1 = s.l[4800]; r1 = s.r[4800]; l2 = s.l[9600]; r2 = s.r[9600];
    };
    float l1, r1, l2, r2;
    impulse (0.0f, l1, r1, l2, r2);
    check ("width 0%: repeats are mono (left-only input lands in the middle)", l1 == r1 && l2 == r2 && l1 > 0.2f, fmt ("%.3f / %.3f", l1, r1));
    impulse (50.0f, l1, r1, l2, r2);
    check ("width 50%: stereo (left input repeats on the left only)", l1 == 0.5f && r1 == 0.0f && r2 == 0.0f && l2 > 0.3f);
    impulse (100.0f, l1, r1, l2, r2);
    check ("width 100%: ping-pong (left, then right, then ...)", l1 > 0.2f && r1 == 0.0f && l2 == 0.0f && r2 > 0.15f,
           fmt ("1st %.3f/%.3f 2nd %.3f", l1, r1, r2));
}

static void testFeedback()
{
    // Decay: each repeat quieter than the one before, at every algorithm.
    for (int a = 0; a < 3; ++a)
    {
        auto p = make (48000, 512, [a] (DelayProcessor& d) { setAlgo (d, a); set (d, pMix, 100.0f); set (d, pAutoGain, 0.0f); set (d, pTime, 100.0f); set (d, pFeedback, 60.0f); set (d, pMod, 0.0f); });
        Stereo s (48000 * 2);
        for (size_t i = 0; i < 480; ++i) s.l[i] = s.r[i] = 0.5f * (float) std::sin (i * 0.2);
        run (*p, s, 512);
        bool decays = true;
        double prev = 1e9;
        for (int k = 1; k < 10; ++k)
        {
            // one whole period per repeat (Diffuse smears a repeat across its period)
            const double e = rms (s.l, (size_t) (k * 4800 - 600), (size_t) (k * 4800 + 4200));
            decays &= e < prev;
            prev = e;
        }
        check (std::string ("feedback 60%: every repeat quieter than the one before (") + algoName (a) + ")", decays);
    }

    // Maximum feedback with loud, dense input in every mode: bounded, finite.
    float worst = 0;
    bool finite = true;
    for (int a = 0; a < 3; ++a)
        for (float width : { 0.0f, 50.0f, 100.0f })
            for (float tone : { -100.0f, 0.0f, 100.0f })
                for (float drive : { 0.0f, 100.0f })
                for (int loopFx = 0; loopFx < 3; ++loopFx)   // none, Lo-Fi 100 %, Shift +12 / -12
                {
                    if (quick && tone != 0.0f) continue;
                    auto p = make (48000, 512, [=] (DelayProcessor& d)
                    {
                        setAlgo (d, a); set (d, pFeedback, 100.0f); set (d, pMix, 100.0f); set (d, pAutoGain, 0.0f);
                        set (d, pWidth, width); set (d, pTone, tone); set (d, pDrive, drive); set (d, pMod, 100.0f);
                        set (d, pTime, 30.0f); set (d, pLowCut, 20.0f); set (d, pHighCut, 20000.0f); set (d, pDiffusion, 100.0f);
                        if (loopFx == 1) set (d, pLofi, 100.0f);
                        if (loopFx == 2) set (d, pShift, a == 1 ? -12.0f : 12.0f);
                    });
                    auto s = noise (48000 * (quick ? 3 : 8), 21, 1.5f);   // +3.5 dBFS dense input
                    for (size_t i = 48000; i < 72000; ++i) s.l[i] = s.r[i] = 1.5f;   // DC step
                    run (*p, s, 512);
                    finite &= allFinite (s);
                    worst = std::max (worst, maxAbs (s));
                }
    check ("feedback 100%, every algorithm/width/tone/drive/Lo-Fi/Shift, +3.5 dBFS noise: bounded", finite && worst <= 2.0f,
           fmt ("peak %.2f (limit 2.0)", worst));

    // At 100 % the repeats still die away once the input stops.
    for (int a = 0; a < 3; ++a)
    {
        auto p = make (48000, 512, [a] (DelayProcessor& d) { neutral (d); setAlgo (d, a); set (d, pTime, 250.0f); set (d, pFeedback, 100.0f); });
        auto s = noise (48000 * 14, 22, 0.3f);
        for (size_t i = 48000 * 2; i < s.size(); ++i) s.l[i] = s.r[i] = 0.0f;
        run (*p, s, 512);
        const double early = rms (s.l, 48000 * 2, 48000 * 4), late = rms (s.l, 48000 * 12, 48000 * 14);
        check (std::string ("feedback 100%: repeats decay after the input stops (") + algoName (a) + ")", late < early * 0.5,
               fmt ("%.1f dB in 10 s", db (late / early)));
    }

    // Tail report: the output is below -80 dB after the reported tail time.
    for (int a = 0; a < 3; ++a)
    {
        auto p = make (48000, 512, [a] (DelayProcessor& d) { setAlgo (d, a); set (d, pTime, 300.0f); set (d, pFeedback, 60.0f); set (d, pMix, 100.0f); set (d, pAutoGain, 0.0f); });
        const double tail = p->getTailSeconds();
        Stereo s ((size_t) ((tail + 1.0) * 48000));
        for (size_t i = 0; i < 4800; ++i) s.l[i] = s.r[i] = (float) std::sin (i * 0.05) * 0.5f;
        run (*p, s, 512);
        float after = 0;
        for (size_t i = (size_t) ((0.1 + tail) * 48000); i < s.size(); ++i) after = std::max ({ after, std::abs (s.l[i]), std::abs (s.r[i]) });
        check (std::string ("tail: below -80 dB within the reported tail (") + algoName (a) + ")", after < 0.5e-4f,
               fmt ("tail %.2f s, residual %.2g", tail, after));
    }
    {
        DelayProcessor p;
        p.getParameters().set (pFreeze, 1.0f);
        check ("tail: Freeze reports an infinite tail", std::isinf (p.getTailSeconds()));
    }
}

static void testFreeze()
{
    for (int a = 0; a < 3; ++a)
    {
        // Same history, then frozen: what comes in afterwards must not matter.
        auto setup = [a] (DelayProcessor& d) { neutral (d); setAlgo (d, a); set (d, pTime, 400.0f); set (d, pFeedback, 50.0f); set (d, pMod, a == 1 ? 0.0f : 30.0f); };
        auto p1 = make (48000, 512, setup), p2 = make (48000, 512, setup);
        auto s1 = noise (48000 * 7, 31, 0.3f), s2 = s1;
        for (size_t i = 48000 * 2 + 4800; i < s2.size(); ++i) { s2.l[i] = 0.0f; s2.r[i] = 0.0f; }   // input differs once frozen
        auto freezeAt = [] (DelayProcessor& d, size_t pos) { set (d, pFreeze, pos >= 48000 * 2 ? 1.0f : 0.0f); };
        run (*p1, s1, 512, 120.0, freezeAt);
        run (*p2, s2, 512, 120.0, freezeAt);
        bool same = true;
        for (size_t i = 48000 * 3; i < s1.size(); ++i) same &= std::abs (s1.l[i] - s2.l[i]) < 1e-6f;
        const double atFreeze = rms (s1.l, 48000 * 3, 48000 * 4), later = rms (s1.l, 48000 * 6, 48000 * 7);
        const double drift = db (later / atFreeze);
        const double allowed = a == 0 ? 6.0 : 1.0;   // tape: wow re-reads lose a little treble per pass
        check (std::string ("freeze: no new input, repeats hold their level (") + algoName (a) + ")",
               same && std::abs (drift) < allowed && atFreeze > 0.05, fmt ("%.2f dB over 3 s", drift));
    }
    // Unfreeze: the repeats die away again, click-free on a sine.
    auto p = make (48000, 256, [] (DelayProcessor& d) { setAlgo (d, 1); set (d, pMix, 60.0f); set (d, pFeedback, 40.0f); });
    auto s = sine (48000 * 6, 48000, 220.0, 0.4f);
    run (*p, s, 256, 120.0, [] (DelayProcessor& d, size_t pos) { set (d, pFreeze, pos >= 48000 && pos < 48000 * 3 ? 1.0f : 0.0f); });
    const float curve = std::max (maxCurvature (s.l, 4800), maxCurvature (s.r, 4800));
    check ("freeze on/off is click-free", curve < clickThreshold, fmt ("max curvature %.4f", curve));
}

static void testClickFree()
{
    // Time sweeps and jumps on a sine, every algorithm. Tape bends the pitch,
    // Digital and Diffuse crossfade: neither may click.
    for (int a = 0; a < 3; ++a)
    {
        auto p = make (48000, 128, [a] (DelayProcessor& d) { setAlgo (d, a); set (d, pMix, 100.0f); set (d, pFeedback, 50.0f); set (d, pAutoGain, 0.0f); });
        auto s = sine (48000 * 8, 48000, 220.0, 0.4f);
        int counter = 0;
        run (*p, s, 128, 120.0, [&] (DelayProcessor& d, size_t pos)
        {
            ++counter;
            if (pos < 48000 * 4) set (d, pTime, 200.0f + 600.0f * (float) std::sin (pos * 1.0e-5));   // smooth sweep
            else                 set (d, pTime, (counter / 50) % 2 ? 90.0f : 1500.0f);              // jumps
            if (pos > 48000 * 6) { set (d, pSync, 1.0f); set (d, pDivision, (float) ((counter / 40) % numDivisions)); }
        });
        const float curve = std::max (maxCurvature (s.l, 4800), maxCurvature (s.r, 4800));
        check (std::string ("time sweeps, jumps and sync division changes are click-free (") + algoName (a) + ")",
               allFinite (s) && curve < clickThreshold, fmt ("max curvature %.4f", curve));
    }
    // Every other control stepping on a sine.
    {
        auto p = make (48000, 64);
        auto s = sine (48000 * 6, 48000, 220.0, 0.4f);
        int counter = 0;
        run (*p, s, 64, 120.0, [&] (DelayProcessor& d, size_t)
        {
            ++counter;
            set (d, pMix,      (counter / 40) % 2 ? 100.0f : 0.0f);
            set (d, pFeedback, (counter / 55) % 2 ? 90.0f : 0.0f);
            set (d, pTone,     (counter / 70) % 2 ? 100.0f : -100.0f);
            set (d, pWidth,    (counter / 85) % 2 ? 100.0f : 0.0f);
            set (d, pLowCut,   (counter / 95) % 2 ? 1500.0f : 20.0f);
            set (d, pHighCut,  (counter / 105) % 2 ? 1500.0f : 20000.0f);
            set (d, pDrive,    (counter / 115) % 2 ? 100.0f : 0.0f);
            set (d, pOffset,   (counter / 125) % 2 ? 50.0f : -50.0f);
            set (d, pDuck,     (counter / 135) % 2 ? 100.0f : 0.0f);
            set (d, pOutput,   (counter / 145) % 2 ? 6.0f : -6.0f);
        });
        const float curve = std::max (maxCurvature (s.l, 100), maxCurvature (s.r, 100));
        check ("step automation of all other controls is click-free", curve < clickThreshold, fmt ("max curvature %.4f", curve));
    }
    // Algorithm switching
    {
        auto p = make (48000, 256, [] (DelayProcessor& d) { set (d, pMix, 100.0f); set (d, pFeedback, 60.0f); });
        auto s = sine (48000 * 5, 48000, 330.0, 0.4f);
        int counter = 0;
        run (*p, s, 256, 120.0, [&] (DelayProcessor& d, size_t) { if (++counter % 28 == 0) setAlgo (d, (counter / 28) % 3); });
        const float curve = std::max (maxCurvature (s.l, 2000), maxCurvature (s.r, 2000));
        check ("algorithm switching (100% wet, feedback 60%) is click-free", allFinite (s) && curve < clickThreshold, fmt ("max curvature %.4f", curve));
    }
    // Bypass
    {
        auto p = make (48000, 256, [] (DelayProcessor& d) { set (d, pMix, 100.0f); });
        auto in = sine (48000 * 3, 48000, 440.0, 0.5f);
        auto s = in;
        run (*p, s, 256, 120.0, [&] (DelayProcessor& d, size_t pos) { d.setBypassed (pos >= 48000); });
        bool exact = true;
        for (size_t i = 48000 + 4800; i < s.size(); ++i) exact &= (s.l[i] == in.l[i] && s.r[i] == in.r[i]);
        const float curve = maxCurvature (s.l, 4800);
        check ("bypass crossfades without clicks and is bit-exact once settled", exact && curve < clickThreshold, fmt ("max curvature %.4f", curve));
    }
}

static void testTapePitch()
{
    // A time change on tape bends the pitch (Doppler), Digital does not.
    auto measure = [] (int algo)
    {
        auto p = make (48000, 256, [algo] (DelayProcessor& d) { neutral (d); setAlgo (d, algo); set (d, pTime, 300.0f); set (d, pFeedback, 0.0f); });
        auto s = sine (48000 * 3, 48000, 1000.0, 0.4f);
        run (*p, s, 256, 120.0, [] (DelayProcessor& d, size_t pos) { if (pos >= 48000) set (d, pTime, 600.0f); });
        // zero-crossing frequency over 30 ms windows after the change
        double lowest = 1e9, highest = 0;
        for (size_t w = 48000 + 2000; w + 1440 < 48000 * 2; w += 1440)
        {
            int zc = 0;
            for (size_t i = w; i < w + 1440; ++i) if (s.l[i - 1] <= 0 && s.l[i] > 0) ++zc;
            lowest = std::min (lowest, zc / 0.03);
            highest = std::max (highest, zc / 0.03);
        }
        return std::pair<double, double> (lowest, highest);
    };
    const auto tape = measure (0), digital = measure (1);
    check ("Tape: a longer time glides the pitch down (like a slowing tape)", tape.first < 900.0, fmt ("lowest %.0f Hz", tape.first));
    check ("Digital: the same change keeps the pitch (crossfading heads)", digital.first > 960.0 && digital.second < 1040.0,
           fmt ("%.0f-%.0f Hz", digital.first, digital.second));
}

static void testDiffusion()
{
    // Each Diffuse repeat is more spread out in time than the one before.
    auto p = make (48000, 512, [] (DelayProcessor& d) { neutral (d); setAlgo (d, 2); set (d, pTime, 200.0f); set (d, pFeedback, 80.0f); set (d, pDiffusion, 100.0f); });
    Stereo s (48000 * 2);
    s.l[0] = s.r[0] = 0.5f;
    run (*p, s, 512);
    auto spread = [&] (int k)
    {
        // energy-weighted standard deviation of the k-th repeat's window
        const size_t from = (size_t) k * 9600 - 200, to = from + 9000;
        double e = 0, m = 0, v = 0;
        for (size_t i = from; i < to; ++i) { const double w = (double) s.l[i] * s.l[i]; e += w; m += w * (double) i; }
        m /= std::max (1e-30, e);
        for (size_t i = from; i < to; ++i) v += (double) s.l[i] * s.l[i] * ((double) i - m) * ((double) i - m);
        return std::sqrt (v / std::max (1e-30, e)) / 48.0;   // ms
    };
    const double s1 = spread (1), s2 = spread (2), s3 = spread (3);
    // The first repeat is only band-limited by the loop filters (60 Hz - 9 kHz): sharp.
    check ("Diffuse: every repeat is more smeared than the last", s1 < 0.5 && s2 > 1.0 && s3 > s2, fmt ("%.2f / %.2f / %.2f ms", s1, s2, s3));
}

static void testDucking()
{
    auto p = make (48000, 512, [] (DelayProcessor& d) { set (d, pDuck, 100.0f); set (d, pDuckRelease, 200.0f); set (d, pMix, 50.0f); });
    auto s = noise (48000 * 3, 41, 0.3f);
    for (size_t i = 48000 * 2; i < s.size(); ++i) s.l[i] = s.r[i] = 0.0f;
    float playing = 1, after = 0;
    run (*p, s, 512, 120.0, [&] (DelayProcessor& d, size_t pos)
    {
        if (pos > 48000 && pos < 48000 * 2) playing = std::min (playing, d.getVisualState().duckGain.load());
        if (pos > 48000 * 2 + 48000 / 2) after = std::max (after, d.getVisualState().duckGain.load());
    });
    check ("ducking: repeats are turned down while playing and come back after", db (playing) < -15.0 && db (after) > -1.0,
           fmt ("%.1f dB playing, %.1f dB after", db (playing), db (after)));
}

static void testSampleRatesAndBlocks()
{
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
    {
        auto p = make (sr, 512);
        auto in = noise ((size_t) sr * 2, 61, 0.25f);
        auto s = in;
        run (*p, s, 512);
        const double g = db (rms (s.l, (size_t) sr) / rms (in.l, (size_t) sr));
        check (fmt ("sample rate %.0f Hz: finite, level near the input with auto gain", sr), allFinite (s) && std::abs (g) < 2.0, fmt ("%.2f dB", g));
    }
    for (int a = 0; a < 3; ++a)
    {
        auto in = noise (48000 * 2, 71, 0.4f);
        auto ref = in;
        { auto p = make (48000, 512, [a] (DelayProcessor& d) { setAlgo (d, a); }); run (*p, ref, 512); }
        float worst = 0;
        for (int block : { 1, 7, 64, 333, 4096, -1 })
        {
            auto p = make (48000, block > 0 ? block : 1024, [a] (DelayProcessor& d) { setAlgo (d, a); });
            auto s = in;
            run (*p, s, block);
            for (size_t i = 0; i < s.size(); ++i) worst = std::max ({ worst, std::abs (s.l[i] - ref.l[i]), std::abs (s.r[i] - ref.r[i]) });
        }
        check (std::string ("block sizes 1..4096 and random give the same result (") + algoName (a) + ")", worst < 1e-3f, fmt ("max diff %.2g", worst));
    }
}

static void testStateAndInstances()
{
    DelayProcessor a;
    dsp::Random rng (5);
    for (int i = 0; i < numParameters; ++i) a.getParameters().set (i, registry()[i].fromNormalised (rng.nextFloat()));
    const auto text = a.saveState();
    DelayProcessor b;
    const bool loaded = b.loadState (text);
    bool same = true;
    for (int i = 0; i < numParameters; ++i) same &= std::abs (a.getParameters().get (i) - b.getParameters().get (i)) < 1e-5f;
    check ("state: serialise / deserialise round trip", loaded && same);

    DelayProcessor c;
    const bool tolerant = c.loadState ("lrc-state 1 lrc.delay 7\ntime=500\nunknownParam=3\nmix=nan\n");
    check ("state: newer version, unknown and invalid values load safely",
           tolerant && c.getParameters().get (pTime) == 500.0f && c.getParameters().get (pMix) == 30.0f && c.getParameters().get (pFeedback) == 35.0f);
    check ("state: other effect type is rejected", ! c.loadState ("lrc-state 1 lrc.chorus 1\nmix=10\n"));

    auto in1 = noise (48000, 81, 0.4f), in2 = noise (48000, 82, 0.4f);
    auto iso1 = in1, iso2 = in2;
    { auto p = make (48000, 256, [] (DelayProcessor& x) { setAlgo (x, 0); }); run (*p, iso1, 256); }
    { auto p = make (48000, 256, [] (DelayProcessor& x) { setAlgo (x, 2); set (x, pFeedback, 70.0f); }); run (*p, iso2, 256); }
    auto p1 = make (48000, 256, [] (DelayProcessor& x) { setAlgo (x, 0); });
    auto p2 = make (48000, 256, [] (DelayProcessor& x) { setAlgo (x, 2); set (x, pFeedback, 70.0f); });
    for (size_t pos = 0; pos < in1.size(); pos += 256)
    {
        float* c1[2] = { in1.l.data() + pos, in1.r.data() + pos };
        float* c2[2] = { in2.l.data() + pos, in2.r.data() + pos };
        const int n = (int) std::min<size_t> (256, in1.size() - pos);
        p1->process (c1, 2, n, { 120.0, true });
        p2->process (c2, 2, n, { 120.0, true });
    }
    bool ident = true;
    for (size_t i = 0; i < in1.size(); ++i) ident &= in1.l[i] == iso1.l[i] && in2.r[i] == iso2.r[i];
    check ("multiple instances share no processing state", ident);
}

static void testInvalidInput()
{
    auto p = make (48000, 512, [] (DelayProcessor& d) { set (d, pFeedback, 95.0f); set (d, pMix, 100.0f); set (d, pTime, 50.0f); });
    auto s = noise (48000 * 2, 91, 0.5f);
    for (size_t i = 1000; i < 1010; ++i) { s.l[i] = NAN; s.r[i] = INFINITY; }
    s.l[2000] = -INFINITY; s.r[3000] = 1e30f; s.l[3001] = 1e-40f;
    run (*p, s, 512);
    check ("NaN / inf / huge / denormal input samples: finite, bounded output", allFinite (s) && maxAbs (s, 3002) < 4.0f, fmt ("peak %.2f", maxAbs (s, 3002)));

    DelayProcessor q;
    q.getParameters().set (pTime, NAN);
    q.getParameters().set (pFeedback, INFINITY);
    q.getParameters().set (pMix, -50.0f);
    check ("invalid parameter values are clamped to valid values",
           q.getParameters().get (pTime) == 375.0f && q.getParameters().get (pFeedback) == 35.0f && q.getParameters().get (pMix) == 0.0f);

    // Mono in/out and a single channel buffer
    auto m = make (48000, 256);
    Stereo s1 = noise (48000, 92, 0.4f, true);
    for (size_t pos = 0; pos < s1.size(); pos += 256)
    {
        float* ch[1] = { s1.l.data() + pos };
        m->process (ch, 1, (int) std::min<size_t> (256, s1.size() - pos), {});
    }
    bool finite = true;
    for (float v : s1.l) finite &= std::isfinite (v);
    check ("mono in / mono out processes and stays finite", finite && rms (s1.l) > 0.1);
}

// Lo-Fi, Shift and M/S (Eko 1.1)
static void testLoopEffects()
{
    // Lo-Fi 100 %: the repeats are quantised to 6 bits (steps of 1/32)
    {
        auto p = make (48000, 512, [] (DelayProcessor& d) { neutral (d); setAlgo (d, 1); set (d, pTime, 100.0f); set (d, pFeedback, 0.0f); set (d, pLofi, 100.0f); });
        auto s = sine (9600, 48000, 330.0, 0.4f);
        for (size_t i = 4800; i < s.size(); ++i) s.l[i] = s.r[i] = 0.0f;
        run (*p, s, 512);
        bool quantised = true; int levels = 0; float last = 1e9f;
        for (size_t i = 4800 + 200; i < 9600; ++i)
        {
            const float q = s.l[i] * 32.0f;
            quantised &= std::abs (q - std::round (q)) < 1.0e-4f;
            if (s.l[i] != last) { ++levels; last = s.l[i]; }
        }
        check ("Lo-Fi 100%: repeats are quantised to 6 bits and held at a low rate", quantised && levels < 4800 / 4,
               fmt ("%.0f changes in 4600 samples", levels));
    }

    // Shift: each pass moves by the interval (zero-crossing pitch of the repeats)
    auto pitchOfRepeats = [] (float semis, double& f1, double& f2, double& f3)
    {
        auto p = make (48000, 512, [semis] (DelayProcessor& d) { neutral (d); setAlgo (d, 1); set (d, pTime, 500.0f); set (d, pFeedback, 90.0f); set (d, pShift, semis); });
        auto s = sine (48000 * 2, 48000, 440.0, 0.4f);
        for (size_t i = 9600; i < s.size(); ++i) s.l[i] = s.r[i] = 0.0f;   // 200 ms tone
        run (*p, s, 512);
        auto freqAround = [&] (size_t centre)
        {
            int zc = 0;
            const size_t from = centre - 2400, to = centre + 2400;   // 100 ms window
            for (size_t i = from; i < to; ++i) if (s.l[i - 1] <= 0 && s.l[i] > 0) ++zc;
            return zc / 0.1;
        };
        // repeat k starts at k * 500 ms; each pass through the shifter adds up to one grain (60 ms)
        f1 = freqAround (24000 + 4800);
        f2 = freqAround (48000 + 4800 + 1440);
        f3 = freqAround (72000 + 4800 + 2880);
    };
    double a1, a2, a3, b1, b2, b3;
    pitchOfRepeats (12.0f, a1, a2, a3);
    pitchOfRepeats (-7.0f, b1, b2, b3);
    check ("Shift +12: repeats at 440, 880, 1760 Hz (shimmer)",
           std::abs (a1 - 440.0) < 15.0 && std::abs (a2 - 880.0) < 40.0 && std::abs (a3 - 1760.0) < 80.0, fmt ("%.0f / %.0f / %.0f Hz", a1, a2, a3));
    check ("Shift -7: repeats at 440, 294, 196 Hz",
           std::abs (b1 - 440.0) < 15.0 && std::abs (b2 - 293.7) < 20.0 && std::abs (b3 - 196.0) < 20.0, fmt ("%.0f / %.0f / %.0f Hz", b1, b2, b3));

    // Switching Shift in, changing it and switching it out on a held tone: no clicks.
    // A shifted loop climbs into the treble (+12 at 60 % feedback reaches ~7 kHz), where a
    // smooth sine already has a large second difference, so the switching run is compared
    // with steady runs of the same settings instead of the fixed -40 dBFS threshold.
    {
        auto runShift = [] (int fixedSetting)
        {
            auto p = make (48000, 128, [] (DelayProcessor& d) { setAlgo (d, 1); set (d, pMix, 100.0f); set (d, pFeedback, 60.0f); set (d, pAutoGain, 0.0f); });
            auto s = sine (48000 * 6, 48000, 220.0, 0.4f);
            int counter = 0;
            run (*p, s, 128, 120.0, [&] (DelayProcessor& d, size_t)
            {
                const int phase = fixedSetting >= 0 ? fixedSetting : (counter / 60) % 4;
                ++counter;
                set (d, pShift, phase == 0 ? 0.0f : phase == 1 ? 7.0f : phase == 2 ? -5.0f : 12.0f);
            });
            return std::pair<float, bool> { std::max (maxCurvature (s.l, 4800), maxCurvature (s.r, 4800)), allFinite (s) };
        };
        float steady = 0.0f;
        for (int k = 0; k < 4; ++k) steady = std::max (steady, runShift (k).first);
        const auto switching = runShift (-1);
        check ("Shift on / changed / off is click-free (no sharper than steady shifting)",
               switching.second && switching.first < std::max (clickThreshold, steady * 1.25f),
               fmt ("max curvature %.4f, steady %.4f", switching.first, steady));
    }

    // The filter display's curve matches the loop: first repeat level vs the model
    for (int algo : { 0, 1, 2 })
    {
        double worst = 0.0;
        std::string where, all;
        for (float f : { 60.0f, 250.0f, 1000.0f, 3000.0f, 6000.0f, 9000.0f })
        {
            const float lc = 150.0f, hc = 5000.0f, tn = -0.4f;
            auto p = make (48000, 512, [&] (DelayProcessor& d)
            {
                neutral (d); setAlgo (d, algo); set (d, pTime, 500.0f); set (d, pFeedback, 0.0f);
                set (d, pLowCut, lc); set (d, pHighCut, hc); set (d, pTone, tn * 100.0f); set (d, pDiffusion, 0.0f);
            });
            auto s = sine (48000, 48000, (double) f, 0.05f);   // quiet: tape saturation stays linear
            for (size_t i = 19200; i < s.size(); ++i) s.l[i] = s.r[i] = 0.0f;
            const double in = 0.05 / std::sqrt (2.0);
            run (*p, s, 512);
            const double measured = db (rms (s.l, 24000 + 4800, 24000 + 14400) / in);
            const double model = loopFilterResponseDb ((Algorithm) algo, lc, hc, tn, f);
            all += fmt (" %.1f/%.1f", measured, model);
            if (std::abs (measured - model) > worst)
            {
                worst = std::abs (measured - model);
                where = fmt ("%.0f Hz: measured %.2f dB, model %.2f dB", f, measured, model);
            }
        }
        check (std::string ("filter display curve matches the loop filters (1 dB): ") + getAlgorithmConfig ((Algorithm) algo).name,
               worst < 1.0, where + " |" + all);
    }

    // M/S
    auto msImpulse = [] (int mode, float inL, float inR, float& l, float& r)
    {
        auto p = make (48000, 512, [mode] (DelayProcessor& d) { neutral (d); setAlgo (d, 1); set (d, pTime, 100.0f); set (d, pFeedback, 0.0f); set (d, pMsMode, (float) mode); });
        Stereo s (9600);
        s.l[0] = inL; s.r[0] = inR;
        run (*p, s, 512);
        l = s.l[4800]; r = s.r[4800];
    };
    float l, r, l2, r2;
    msImpulse (0, 0.5f, 0.0f, l, r);
    check ("M/S Stereo: the repeats keep their side (left stays left)", l == 0.5f && r == 0.0f);
    msImpulse (1, 0.5f, 0.0f, l, r);
    check ("M/S Mid: a left-only sound repeats in the centre", l == 0.25f && r == 0.25f, fmt ("%.3f / %.3f", l, r));
    msImpulse (2, 0.5f, 0.5f, l, r);
    msImpulse (2, 0.5f, 0.0f, l2, r2);
    check ("M/S Side: a centred sound has no repeats, a side sound repeats out of phase",
           l == 0.0f && r == 0.0f && l2 == 0.25f && r2 == -0.25f, fmt ("%.3f / %.3f", l2, r2));
    {
        auto p = make (48000, 128, [] (DelayProcessor& d) { set (d, pMix, 100.0f); set (d, pFeedback, 50.0f); set (d, pAutoGain, 0.0f); });
        auto s = sine (48000 * 4, 48000, 220.0, 0.4f);
        for (size_t i = 0; i < s.size(); ++i) s.r[i] = 0.4f * (float) std::sin (2.0 * 3.14159265358979 * 330.0 * (double) i / 48000.0);
        int counter = 0;
        run (*p, s, 128, 120.0, [&] (DelayProcessor& d, size_t) { ++counter; set (d, pMsMode, (float) ((counter / 50) % 3)); });
        const float curve = std::max (maxCurvature (s.l, 4800), maxCurvature (s.r, 4800));
        check ("M/S mode changes are click-free", curve < clickThreshold, fmt ("max curvature %.4f", curve));
    }

    // Freeze still holds with Shift and Lo-Fi on (both leave a frozen loop alone)
    {
        auto p = make (48000, 512, [] (DelayProcessor& d) { neutral (d); setAlgo (d, 1); set (d, pTime, 400.0f); set (d, pFeedback, 50.0f); set (d, pShift, 12.0f); set (d, pLofi, 80.0f); });
        auto s = noise (48000 * 7, 33, 0.3f);
        run (*p, s, 512, 120.0, [] (DelayProcessor& d, size_t pos) { set (d, pFreeze, pos >= 48000 * 2 ? 1.0f : 0.0f); });
        const double drift = db (rms (s.l, 48000 * 6, 48000 * 7) / rms (s.l, 48000 * 3, 48000 * 4));
        check ("freeze holds with Shift and Lo-Fi on", std::abs (drift) < 1.0, fmt ("%.2f dB over 3 s", drift));
    }
}

static void testLongRun()
{
    const int seconds = quick ? 20 : 300;
    for (int a = 0; a < 3; ++a)
    {
        auto p = make (48000, 512, [a] (DelayProcessor& d) { setAlgo (d, a); set (d, pFeedback, 95.0f); set (d, pMod, 100.0f); set (d, pWidth, 100.0f); set (d, pDrive, 50.0f); set (d, pTime, 120.0f); });
        dsp::Random rng (101);
        Stereo s (512);
        bool finite = true; float peak = 0;
        for (int b = 0; b < seconds * 48000 / 512 / 3; ++b)
        {
            for (int i = 0; i < 512; ++i) s.l[(size_t) i] = s.r[(size_t) i] = rng.nextBipolar() * 0.3f;
            float* ch[2] = { s.l.data(), s.r.data() };
            p->process (ch, 2, 512, {});
            finite &= allFinite (s);
            peak = std::max (peak, maxAbs (s));
        }
        check (fmt ("long run: %.0f s with 95%% feedback, ping-pong, full mod stays stable", seconds / 3) + " (" + algoName (a) + ")",
               finite && peak < 4.0f, fmt ("peak %.2f", peak));
    }
}

static void testRandomization()
{
    const auto& reg = registry();
    std::vector<float> defaults ((size_t) reg.size());
    for (int i = 0; i < reg.size(); ++i) defaults[(size_t) i] = reg[i].defaultValue;

    bool inRange = true, profileAlgo = true, deterministic = true, stable = true;
    std::string where;
    for (const auto& prof : randomizationProfiles())
        for (std::uint64_t seed = 1; seed <= (quick ? 20u : 100u); ++seed)
        {
            random::RandomizeOptions o; o.seed = seed;
            const auto v = random::RandomizationEngine::apply (reg, defaults, prof, o);
            deterministic &= v == random::RandomizationEngine::apply (reg, defaults, prof, o);
            for (auto& c : prof.constraints)
            {
                const int i = reg.indexOf (c.id);
                if (c.choices.empty())
                {
                    // dependencies may tighten a range, never widen it
                    if (v[(size_t) i] < c.minValue - 1e-3f || v[(size_t) i] > c.maxValue + 1e-3f) { inRange = false; where = prof.id + " " + c.id; }
                }
                else if (std::find (c.choices.begin(), c.choices.end(), (int) v[(size_t) i]) == c.choices.end()) profileAlgo = false;
            }
            if (v[(size_t) pFeedback] > 80.0f && v[(size_t) pMix] > 45.0f + 1e-3f) { inRange = false; where = prof.id + " mix rule"; }
            if (v[(size_t) pTime] > 900.0f && v[(size_t) pFeedback] > 75.0f + 1e-3f) { inRange = false; where = prof.id + " time rule"; }
            if (v[(size_t) pFreeze] != 0.0f || v[(size_t) pSync] != 0.0f) { inRange = false; where = prof.id + " freeze/sync"; }

            if (seed <= 3)
            {
                auto p = std::make_unique<DelayProcessor>();
                for (int i = 0; i < reg.size(); ++i) p->getParameters().set (i, v[(size_t) i]);
                p->prepare ({ 48000, 512, 2 });
                auto s = noise (48000, seed, 0.4f);
                run (*p, s, 512);
                stable &= allFinite (s) && maxAbs (s) < 4.0f;
            }
        }
    check ("randomize: values stay inside every profile's ranges and rules", inRange, where);
    check ("randomize: profiles choose only their allowed algorithms", profileAlgo);
    check ("randomize: same seed gives the same result", deterministic);
    check ("randomize: 7 profiles with the shared ids", randomizationProfiles().size() == 7 && findProfile ("lush") >= 0 && findProfile ("experimental") >= 0);

    random::RandomizeOptions o; o.seed = 9; o.locked.assign ((size_t) reg.size(), false); o.locked[(size_t) pTime] = true;
    const auto lockedRun = random::RandomizationEngine::apply (reg, defaults, randomizationProfiles()[6], o);
    check ("randomize: a locked parameter is untouched", lockedRun[(size_t) pTime] == 375.0f);
    check ("randomize: randomized settings all process stably", stable);
}

static void testPresetsData()
{
    bool ok = true;
    std::string bad;
    std::vector<std::string> categories;
    for (auto& p : factoryPresets())
    {
        for (auto& [id, v] : p.values)
        {
            const auto* d = registry().find (id);
            if (d == nullptr || d->clamp (v) != v) { ok = false; bad = std::string (p.name) + " " + id; }
            if (std::string (id) == ids::freeze || std::string (id) == ids::bypass) { ok = false; bad = std::string (p.name) + " freeze/bypass"; }
        }
        if (std::find (categories.begin(), categories.end(), p.category) == categories.end()) categories.push_back (p.category);
    }
    check ("factory presets: at least 15, all ids valid and values in range", ok && factoryPresets().size() >= 15,
           fmt ("%.0f presets in %.0f categories", (double) factoryPresets().size(), (double) categories.size()) + (bad.empty() ? "" : " " + bad));
    bool stable = true;
    for (auto& fp : factoryPresets())
    {
        auto p = std::make_unique<DelayProcessor>();
        for (auto& [id, v] : fp.values) p->getParameters().set (id, v);
        p->prepare ({ 48000, 512, 2 });
        auto s = noise (48000 * 2, 7, 0.4f);
        run (*p, s, 512);
        stable &= allFinite (s) && maxAbs (s) < 4.0f;
    }
    check ("factory presets all process stably", stable);
}

static void testFocusBand()
{
    // Only the band goes to the delay: a 100 Hz tone below a 1-8 kHz band has no repeats.
    auto p = make (48000, 512, [] (DelayProcessor& d)
    {
        neutral (d); setAlgo (d, 1); set (d, pTime, 100.0f); set (d, pFeedback, 50.0f); set (d, pMix, 50.0f);
        set (d, pBandOn, 1.0f); set (d, pBandLow, 1000.0f); set (d, pBandHigh, 8000.0f);
    });
    Stereo s (48000);
    for (size_t i = 0; i < 2400; ++i) s.l[i] = s.r[i] = 0.4f * (float) std::sin (2.0 * 3.14159265358979 * 100.0 * (double) i / 48000.0);
    run (*p, s, 512);
    const double tailLow = rms (s.l, 4800 + 600, 4800 + 2400);
    check ("focus band: 100 Hz below a 1-8 kHz band is not repeated", db (tailLow / 0.28) < -40.0, fmt ("repeat %.1f dB", db (tailLow / 0.28)));

    auto q = make (48000, 512, [] (DelayProcessor& d)
    {
        neutral (d); setAlgo (d, 1); set (d, pTime, 100.0f); set (d, pFeedback, 50.0f); set (d, pMix, 50.0f);
        set (d, pBandOn, 1.0f); set (d, pBandLow, 1000.0f); set (d, pBandHigh, 8000.0f);
    });
    Stereo t (48000);
    for (size_t i = 0; i < 2400; ++i) t.l[i] = t.r[i] = 0.4f * (float) std::sin (2.0 * 3.14159265358979 * 3000.0 * (double) i / 48000.0);
    run (*q, t, 512);
    const double tailMid = rms (t.l, 4800 + 600, 4800 + 2400);
    check ("focus band: 3 kHz inside the band is repeated", db (tailMid / 0.28) > -6.0, fmt ("repeat %.1f dB", db (tailMid / 0.28)));
}

static void testAutoGain()
{
    const size_t n = 48000 * 10;
    // While playing: extreme settings stay near the input level.
    double worst = 0;
    for (int a = 0; a < 3; ++a)
    {
        auto p = make (48000, 512, [a] (DelayProcessor& d) { setAlgo (d, a); set (d, pMix, 70.0f); set (d, pFeedback, 85.0f); set (d, pDrive, 80.0f); set (d, pTime, 150.0f); });
        auto in = pink (n, 40 + (std::uint64_t) a, 0.2f);
        auto s = in;
        run (*p, s, 512);
        const double d = db ((rms (s.l, n - 48000 * 4) + rms (s.r, n - 48000 * 4)) / (rms (in.l, n - 48000 * 4) + rms (in.r, n - 48000 * 4)));
        worst = std::max (worst, std::abs (d));
    }
    check ("auto gain keeps heavy delay settings near the input level while playing", worst < 1.5, fmt ("worst %.2f dB", worst));

    // When the input stops, the correction holds: no pumping, the tail is not lifted.
    for (int a = 0; a < 3; ++a)
    {
        auto p = make (48000, 512, [a] (DelayProcessor& d) { setAlgo (d, a); set (d, pMix, 50.0f); set (d, pFeedback, 75.0f); set (d, pTime, 400.0f); });
        auto s = pink (n, 50, 0.25f);
        for (size_t i = 48000 * 5; i < n; ++i) s.l[i] = s.r[i] = 0.0f;
        float atStop = 0, lo = 1e9f, hi = -1e9f;
        run (*p, s, 512, 120.0, [&] (DelayProcessor& d, size_t pos)
        {
            const float g = d.getVisualState().autoGainDb.load();
            if (pos < 48000 * 5) atStop = g;
            else { lo = std::min (lo, g); hi = std::max (hi, g); }
        });
        check (std::string ("auto gain holds while the repeats ring out: no pumping, no lift (") + algoName (a) + ")",
               hi - atStop < 0.3f && atStop - lo < 0.6f, fmt ("%.2f dB at stop, %.2f..%.2f after", atStop, lo, hi));
    }

    // Ducking is not chased: auto gain measures before the ducking.
    {
        auto withDuck = make (48000, 512, [] (DelayProcessor& d) { set (d, pMix, 100.0f); set (d, pDuck, 100.0f); });
        auto noDuck = make (48000, 512, [] (DelayProcessor& d) { set (d, pMix, 100.0f); });
        auto s1 = pink (n, 60, 0.25f), s2 = s1;
        run (*withDuck, s1, 512);
        run (*noDuck, s2, 512);
        const float g1 = withDuck->getVisualState().autoGainDb.load(), g2 = noDuck->getVisualState().autoGainDb.load();
        check ("auto gain ignores ducking (same correction with and without)", std::abs (g1 - g2) < 0.3f, fmt ("%.2f vs %.2f dB", g1, g2));
        check ("auto gain never boosts more than +6 dB", g1 <= 6.01f && g2 <= 6.01f);
    }
}

static void measureCpu()
{
    for (int a = 0; a < 3; ++a)
    {
        auto p = make (48000, 512, [a] (DelayProcessor& d) { setAlgo (d, a); set (d, pMod, 50.0f); });
        auto s = noise (48000 * 10, 3, 0.3f);
        const auto t0 = std::chrono::steady_clock::now();
        run (*p, s, 512);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  CPU %-8s %.2f%% of one core at 48 kHz stereo (%.3f s for 10 s), latency %d samples\n",
                     algoName (a), secs / 10.0 * 100.0, secs, p->getLatencySamples());
    }
    // Worst case: band on, ducking, algorithm crossfade running all the time
    auto p = make (48000, 512, [] (DelayProcessor& d) { set (d, pBandOn, 1.0f); set (d, pDuck, 50.0f); set (d, pMod, 100.0f); });
    auto s = noise (48000 * 10, 4, 0.3f);
    int counter = 0;
    const auto t0 = std::chrono::steady_clock::now();
    run (*p, s, 512, 120.0, [&] (DelayProcessor& d, size_t) { if (++counter % 6 == 0) setAlgo (d, (counter / 6) % 3); });
    const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    std::printf ("  CPU worst case (band, duck, constant algorithm crossfades) %.2f%%\n", secs / 10.0 * 100.0);
}

int main (int argc, char** argv)
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);
    for (int i = 1; i < argc; ++i) if (std::strcmp (argv[i], "--quick") == 0) quick = true;

    testSilence();
    testMixZero();
    testEchoTimes();
    testSync();
    testWidth();
    testFeedback();
    testFreeze();
    testClickFree();
    testTapePitch();
    testDiffusion();
    testDucking();
    testLoopEffects();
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
