// Reverb (Norrsken) DSP tests. Plain C++ against the EffectModule (no JUCE, no plugin
// wrapper), so they test exactly the code a FLORA host would run.
//
// Usage: ReverbDspTest [--quick] [--levels]

#include "Effects/Reverb/ReverbProcessor.h"
#include "Effects/Reverb/ReverbRandomizer.h"
#include "Effects/Reverb/ReverbPresets.h"

#include <chrono>
#include <complex>
#include <cstdio>
#include <cstring>
#include <functional>
#include <vector>

using namespace lrc;
using namespace lrc::reverb;

namespace
{
    int failures = 0, checks = 0;
    bool quick = false;
    constexpr double piD = 3.14159265358979323846;
    constexpr double sr48 = 48000.0;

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

    Stereo noise (size_t n, std::uint64_t seed, float amp = 0.5f)
    {
        dsp::Random rng (seed);
        Stereo s (n);
        for (size_t i = 0; i < n; ++i) { s.l[i] = rng.nextBipolar() * amp; s.r[i] = rng.nextBipolar() * amp; }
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
        for (size_t i = 0; i < n; ++i) s.l[i] = s.r[i] = amp * (float) std::sin (2.0 * piD * hz * (double) i / sr);
        return s;
    }

    double rms (const std::vector<float>& x, size_t from = 0, size_t to = SIZE_MAX)
    {
        double s = 0; size_t n = 0;
        for (size_t i = from; i < std::min (to, x.size()); ++i) { s += (double) x[i] * x[i]; ++n; }
        return n ? std::sqrt (s / (double) n) : 0.0;
    }
    double rms2 (const Stereo& x, size_t from = 0, size_t to = SIZE_MAX)
    {
        const double a = rms (x.l, from, to), b = rms (x.r, from, to);
        return std::sqrt (0.5 * (a * a + b * b));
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

    // Power spectrum (Hann window) of x[from .. from + n), n a power of two
    std::vector<double> spectrum (const std::vector<float>& x, size_t from, size_t n)
    {
        std::vector<std::complex<double>> a (n);
        for (size_t i = 0; i < n; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2.0 * piD * (double) i / (double) n);
            a[i] = from + i < x.size() ? w * x[from + i] : 0.0;
        }
        for (size_t i = 1, j = 0; i < n; ++i)
        {
            size_t bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (a[i], a[j]);
        }
        for (size_t len = 2; len <= n; len <<= 1)
        {
            const auto wl = std::polar (1.0, -2.0 * piD / (double) len);
            for (size_t i = 0; i < n; i += len)
            {
                std::complex<double> w (1.0);
                for (size_t k = 0; k < len / 2; ++k)
                {
                    const auto u = a[i + k], v = a[i + k + len / 2] * w;
                    a[i + k] = u + v;
                    a[i + k + len / 2] = u - v;
                    w *= wl;
                }
            }
        }
        std::vector<double> p (n / 2);
        for (size_t k = 0; k < n / 2; ++k) p[k] = std::norm (a[k]);
        return p;
    }
    // Energy between two frequencies, averaged over several windows of both channels
    double bandEnergy (const Stereo& s, size_t from, size_t to, double lo, double hi, double sr = sr48)
    {
        constexpr size_t n = 8192;
        double e = 0;
        for (size_t at = from; at + n <= to; at += n / 2)
            for (const auto* ch : { &s.l, &s.r })
            {
                const auto p = spectrum (*ch, at, n);
                for (size_t k = (size_t) (lo * n / sr); k <= (size_t) (hi * n / sr) && k < p.size(); ++k) e += p[k];
            }
        return e;
    }

    using Setup = std::function<void (ReverbProcessor&)>;
    void set (ReverbProcessor& p, int index, float v) { p.getParameters().set (index, v); }
    const char* modeName (int m)
    {
        static const char* names[] { "Shimmer", "Bloom", "Cloud", "Chorale", "Swell", "Echo" };
        return names[std::clamp (m, 0, numModes - 1)];
    }

    // 100 % wet, no auto gain, no pre-delay, low cut off: the sound of the mode itself
    void wet (ReverbProcessor& p, int mode)
    {
        set (p, pMode, (float) mode); set (p, pMix, 100.0f); set (p, pAutoGain, 0.0f);
        set (p, pPreDelay, 0.0f); set (p, pLowCut, 20.0f);
    }

    std::unique_ptr<ReverbProcessor> make (double sr, int block, const Setup& setup = {})
    {
        auto p = std::make_unique<ReverbProcessor>();
        if (setup) setup (*p);
        p->prepare ({ sr, block, 2 });   // prepare/reset after setting params: smoothers start at target
        return p;
    }

    void run (ReverbProcessor& p, Stereo& s, int block,
              const std::function<void (ReverbProcessor&, size_t)>& perBlock = {})
    {
        dsp::Random rng (77);
        size_t pos = 0;
        while (pos < s.size())
        {
            int n = block > 0 ? block : 1 + (int) (rng.nextFloat() * 1023.0f);
            n = (int) std::min ((size_t) n, s.size() - pos);
            if (perBlock) perBlock (p, pos);
            float* ch[2] = { s.l.data() + pos, s.r.data() + pos };
            p.process (ch, 2, n, { 120.0, true });
            pos += (size_t) n;
        }
    }

    Stereo impulse (size_t n, size_t at = 100)
    {
        Stereo s (n);
        s.l[at] = s.r[at] = 1.0f;
        return s;
    }

    // Energy envelope in windows of `ms` (both channels), in dB
    std::vector<double> envelope (const Stereo& s, double ms, double sr = sr48)
    {
        const size_t w = (size_t) (ms * 0.001 * sr);
        std::vector<double> e;
        for (size_t at = 0; at + w <= s.size(); at += w) e.push_back (db (rms2 (s, at, at + w)));
        return e;
    }

    // Decay time to -60 dB from the Schroeder integral, fitted between -5 and -25 dB
    double measureT60 (const Stereo& s, double sr = sr48)
    {
        std::vector<double> integ (s.size());
        double acc = 0;
        for (size_t i = s.size(); i-- > 0;) { acc += (double) s.l[i] * s.l[i] + (double) s.r[i] * s.r[i]; integ[i] = acc; }
        const double total = integ[0];
        double t5 = -1, t25 = -1;
        for (size_t i = 0; i < s.size(); ++i)
        {
            const double d = 10.0 * std::log10 (std::max (1e-30, integ[i] / total));
            if (t5 < 0 && d <= -5.0) t5 = (double) i / sr;
            if (t25 < 0 && d <= -25.0) { t25 = (double) i / sr; break; }
        }
        return t5 >= 0 && t25 > t5 ? 3.0 * (t25 - t5) : -1.0;
    }

    double correlation (const std::vector<float>& a, const std::vector<float>& b, size_t from, size_t to)
    {
        double ab = 0, aa = 0, bb = 0;
        for (size_t i = from; i < std::min (to, a.size()); ++i) { ab += (double) a[i] * b[i]; aa += (double) a[i] * a[i]; bb += (double) b[i] * b[i]; }
        return ab / std::sqrt (std::max (1e-30, aa * bb));
    }
}

static void testSilenceAndMixZero()
{
    for (int m = 0; m < numModes; ++m)
    {
        auto p = make (sr48, 512, [m] (ReverbProcessor& d) { set (d, pMode, (float) m); set (d, pMix, 100.0f); });
        Stereo s (48000);
        run (*p, s, 512);
        check (std::string ("silence in, silence out (") + modeName (m) + ")", maxAbs (s) == 0.0f);
    }

    // Mix 0: the input, bit for bit, whatever else is set
    dsp::Random rng (3);
    bool exact = true;
    for (int m = 0; m < numModes; ++m)
    {
        auto p = make (sr48, 512, [m, &rng] (ReverbProcessor& d)
        {
            for (int i = 0; i < numParameters; ++i) d.getParameters().set (i, registry()[i].fromNormalised (rng.nextFloat()));
            set (d, pMode, (float) m); set (d, pMix, 0.0f); set (d, pBandOn, 0.0f); set (d, pBypass, 0.0f);
            set (d, pDelta, 0.0f); set (d, pOutput, 0.0f); set (d, pFreeze, 0.0f);
        });
        const auto in = noise (48000, 11 + (std::uint64_t) m, 0.4f);
        auto s = in;
        run (*p, s, 333);
        for (size_t i = 0; i < s.size(); ++i) exact &= s.l[i] == in.l[i] && s.r[i] == in.r[i];
    }
    check ("mix 0% with random other settings: the input, bit-exact (all modes)", exact);
}

static void testDecayAndAir()
{
    for (float decay : { 1.5f, 6.0f })
    {
        auto p = make (sr48, 512, [decay] (ReverbProcessor& d) { wet (d, 0); set (d, pGlow, 0.0f); set (d, pAir, 0.0f); set (d, pDecay, decay); });
        auto s = impulse ((size_t) (sr48 * decay * 2.5));
        run (*p, s, 512);
        const double t60 = measureT60 (s);
        // The top rings shorter than the low end (Air 0): the broadband decay lies between
        check (fmt ("Decay %.1f s: the measured decay is between 0.5x and 1.1x (%.2f s)", decay, t60),
               t60 > 0.5 * decay && t60 < 1.1 * decay);
    }

    // Air right: the top keeps ringing; left: it dies first
    double drop[2] {};
    for (int k = 0; k < 2; ++k)
    {
        const float air = k == 0 ? 100.0f : -100.0f;
        auto p = make (sr48, 512, [air] (ReverbProcessor& d) { wet (d, 0); set (d, pGlow, 0.0f); set (d, pAir, air); set (d, pDecay, 4.0f); });
        auto s = noise ((size_t) (sr48 * 3.0), 5, 0.3f);
        for (size_t i = (size_t) (0.3 * sr48); i < s.size(); ++i) s.l[i] = s.r[i] = 0.0f;
        run (*p, s, 512);
        const size_t e0 = (size_t) (0.35 * sr48), e1 = e0 + 16384, l0 = (size_t) (2.0 * sr48), l1 = l0 + 16384;
        const double early = db (std::sqrt (bandEnergy (s, e0, e1, 4000, 12000) / bandEnergy (s, e0, e1, 100, 1000)));
        const double late = db (std::sqrt (bandEnergy (s, l0, l1, 4000, 12000) / bandEnergy (s, l0, l1, 100, 1000)));
        drop[k] = early - late;
    }
    check ("Air: the top fades much faster at Warmth than at Air", drop[1] > drop[0] + 6.0,
           fmt ("top vs low end falls %.1f dB (Air) / %.1f dB (Warmth)", drop[0], drop[1]));
}

static void testStereo()
{
    for (int m = 0; m < numModes; ++m)
    {
        auto p = make (sr48, 512, [m] (ReverbProcessor& d) { wet (d, m); });
        auto s = noise ((size_t) (sr48 * 2.0), 21, 0.3f);
        for (size_t i = 0; i < s.size(); ++i) s.r[i] = s.l[i];   // mono in
        run (*p, s, 512);
        const double c = correlation (s.l, s.r, (size_t) sr48, s.size());
        // Swell's wet signal carries the (swelled) direct sound, which is as mono as the input
        const double limit = m == (int) Mode::swell ? 0.7 : 0.5;
        check (fmt ("mono in, wide out: left/right correlation below %.1f (", limit) + modeName (m) + ")", std::abs (c) < limit, fmt ("%.2f", c));
    }
}

static void testShimmer()
{
    double oct[2] {};
    for (int k = 0; k < 2; ++k)
    {
        const float glow = k == 0 ? 0.0f : 80.0f;
        auto p = make (sr48, 512, [glow] (ReverbProcessor& d) { wet (d, 0); set (d, pGlow, glow); set (d, pDecay, 5.0f); });
        auto s = sine ((size_t) (sr48 * 3.0), sr48, 440.0, 0.3f);
        run (*p, s, 512);
        const size_t a = (size_t) (1.5 * sr48), b = s.size();
        oct[k] = db (std::sqrt (bandEnergy (s, a, b, 840, 920) / bandEnergy (s, a, b, 420, 460)));
    }
    check ("Shimmer: no octave at Aurora 0, a strong octave at Aurora 80", oct[0] < -30.0 && oct[1] > -12.0,
           fmt ("880 Hz vs 440 Hz: %.1f / %.1f dB", oct[0], oct[1]));
}

static void testBloom()
{
    auto peakTime = [] (int mode, float glow)
    {
        auto p = make (sr48, 512, [mode, glow] (ReverbProcessor& d) { wet (d, mode); set (d, pGlow, glow); set (d, pDecay, 4.0f); });
        auto s = impulse ((size_t) (sr48 * 4.0));
        run (*p, s, 512);
        const auto e = envelope (s, 50.0);
        return (double) (std::max_element (e.begin(), e.end()) - e.begin()) * 0.05;
    };
    const double slow = peakTime (1, 80.0f), fast = peakTime (1, 0.0f), plain = peakTime (0, 0.0f);
    check ("Bloom: the tail peaks late at Aurora 80, early at Aurora 0", slow > 0.8 && fast < 0.4 && plain < 0.25,
           fmt ("peak at %.2f s / %.2f s (plain core %.2f s)", slow, fast, plain));
}

static void testCloud()
{
    // Cloud is a haze: a softer, later onset (no attack of its own) and a wider smear of a
    // pure tone (the deep, slow modulation) than the plain core.
    auto onset = [] (int mode, float glow)
    {
        auto p = make (sr48, 512, [mode, glow] (ReverbProcessor& d) { wet (d, mode); set (d, pGlow, glow); });
        auto s = impulse ((size_t) (sr48 * 1.5));
        run (*p, s, 512);
        const auto e = envelope (s, 10.0);
        const double top = *std::max_element (e.begin(), e.end());
        for (size_t i = 0; i < e.size(); ++i) if (e[i] >= top - 6.0) return (double) i * 0.01;
        return 0.0;
    };
    auto smear = [] (int mode, float glow)
    {
        auto p = make (sr48, 512, [mode, glow] (ReverbProcessor& d) { wet (d, mode); set (d, pGlow, glow); set (d, pDecay, 6.0f); });
        auto s = sine ((size_t) (sr48 * 4.0), sr48, 1000.0, 0.3f);
        run (*p, s, 512);
        const double inside = bandEnergy (s, (size_t) (1.5 * sr48), s.size(), 994.0, 1006.0);
        const double near = bandEnergy (s, (size_t) (1.5 * sr48), s.size(), 940.0, 1060.0);
        return db (std::sqrt ((near - inside) / inside));
    };
    const double cloudOnset = onset (2, 80.0f), plainOnset = onset (0, 0.0f);
    check ("Cloud: a soft onset, later than the plain core's", cloudOnset > 1.5 * plainOnset + 0.02,
           fmt ("within 6 dB of the peak after %.0f ms vs %.0f ms", cloudOnset * 1000.0, plainOnset * 1000.0));
    const double cloudSmear = smear (2, 80.0f), plainSmear = smear (0, 0.0f);
    check ("Cloud: a pure tone smears wider than in the plain core", cloudSmear > plainSmear + 3.0,
           fmt ("energy beside 1 kHz %.1f dB vs %.1f dB", cloudSmear, plainSmear));
}

static void testChorale()
{
    // The formants make the spectrum peaky: the spread of third-octave levels grows
    auto spread = [] (int mode, float glow)
    {
        auto p = make (sr48, 512, [mode, glow] (ReverbProcessor& d) { wet (d, mode); set (d, pGlow, glow); });
        auto s = pink ((size_t) (sr48 * 3.0), 31, 0.25f);
        run (*p, s, 512);
        std::vector<double> levels;
        for (double f = 250.0; f < 4000.0; f *= 1.26)
            levels.push_back (10.0 * std::log10 (std::max (1e-30, bandEnergy (s, (size_t) sr48, s.size(), f, f * 1.26) / (f * 0.26))));
        double mean = 0; for (double v : levels) mean += v; mean /= (double) levels.size();
        double var = 0; for (double v : levels) var += (v - mean) * (v - mean);
        return std::sqrt (var / (double) levels.size());
    };
    const double choir = spread (3, 90.0f), plain = spread (0, 0.0f);
    check ("Chorale: vowel formants shape the tail", choir > plain + 2.0, fmt ("level spread %.1f dB vs %.1f dB", choir, plain));
}

static void testSwell()
{
    auto p = make (sr48, 512, [] (ReverbProcessor& d) { wet (d, 4); set (d, pGlow, 30.0f); set (d, pDecay, 2.0f); });
    Stereo s ((size_t) (sr48 * 4.0));
    const size_t period = (size_t) sr48;
    for (size_t i = 0; i < s.size(); ++i)
    {
        const double t = (double) (i % period) / sr48;
        s.l[i] = s.r[i] = (float) (0.5 * std::exp (-t * 3.0) * std::sin (2.0 * piD * 220.0 * (double) i / sr48));
    }
    const auto in = s;
    run (*p, s, 512);
    double attack = 0, body = 0;
    for (int k = 1; k < 4; ++k)
    {
        const size_t at = (size_t) k * period;
        attack += db (rms2 (s, at, at + 1440) / rms2 (in, at, at + 1440));
        body += db (rms2 (s, at + 14400, at + 24000) / rms2 (in, at + 14400, at + 24000));
    }
    attack /= 3; body /= 3;
    check ("Swell: every note fades in (the attack is gone, the body is there)", attack < -15.0 && body > attack + 12.0,
           fmt ("first 30 ms %.1f dB, 300-500 ms %.1f dB re the input", attack, body));
}

static void testEcho()
{
    auto p = make (sr48, 512, [] (ReverbProcessor& d) { wet (d, 5); set (d, pSize, 50.0f); set (d, pGlow, 50.0f); });
    auto s = impulse ((size_t) (sr48 * 2.0), 0);
    run (*p, s, 512);
    const auto e = envelope (s, 5.0);
    const double base = 0.11 + 0.32 * 0.5;
    const size_t at = (size_t) (base / 0.005);
    double around = -200, before = -200;
    for (size_t i = at - 3; i <= at + 3; ++i) around = std::max (around, e[i]);
    for (size_t i = at - 14; i < at - 5; ++i) before = std::max (before, e[i]);
    check ("Echo: the first repeat stands out at the head time", around > before + 6.0,
           fmt ("%.1f dB at %.0f ms vs %.1f dB before", around, base * 1000.0, before));
}

static void testFreeze()
{
    const Setup setup = [] (ReverbProcessor& d) { wet (d, 0); set (d, pGlow, 50.0f); set (d, pDecay, 3.0f); };
    const size_t n = (size_t) (sr48 * (quick ? 8.0 : 14.0));
    const size_t freezeAt = (size_t) sr48, thawAt = n - (size_t) (sr48 * 3.5);
    auto makeInput = [n, freezeAt] (bool extra)
    {
        auto s = noise (n, 41, 0.3f);
        for (size_t i = freezeAt; i < s.size(); ++i) s.l[i] = s.r[i] = 0.0f;
        if (extra)   // a loud tone while frozen
            for (size_t i = freezeAt + (size_t) (0.5 * sr48); i < freezeAt + (size_t) (3.0 * sr48); ++i)
                s.l[i] = s.r[i] = 0.5f * (float) std::sin (2.0 * piD * 1000.0 * (double) i / sr48);
        return s;
    };
    const auto perBlock = [freezeAt, thawAt] (ReverbProcessor& d, size_t pos)
    {
        set (d, pFreeze, pos >= freezeAt && pos < thawAt ? 1.0f : 0.0f);
    };
    auto a = makeInput (false), b = makeInput (true);
    { auto p = make (sr48, 480, setup); run (*p, a, 480, perBlock); }
    { auto p = make (sr48, 480, setup); run (*p, b, 480, perBlock); }

    const double held1 = db (rms2 (a, freezeAt + (size_t) sr48, freezeAt + 2 * (size_t) sr48));
    const double held2 = db (rms2 (a, thawAt - (size_t) sr48, thawAt));
    check ("Freeze holds the tail (level steady, still sounding)", std::abs (held2 - held1) < 3.0 && held2 > -40.0,
           fmt ("%.1f dB after 1 s, %.1f dB at the end", held1, held2));
    float diff = 0;
    for (size_t i = 0; i < a.size(); ++i) diff = std::max ({ diff, std::abs (a.l[i] - b.l[i]), std::abs (a.r[i] - b.r[i]) });
    check ("Freeze ignores new input", diff < 1.0e-6f, fmt ("max difference %.2g", diff));
    const double after = db (rms2 (a, thawAt + (size_t) (2.5 * sr48), thawAt + (size_t) (3.0 * sr48)));
    check ("Freeze off: the tail decays again", after < held2 - 30.0, fmt ("%.1f dB 2.5 s later", after));
}

static void testDuck()
{
    auto level = [] (float duck)
    {
        auto p = make (sr48, 512, [duck] (ReverbProcessor& d) { set (d, pMode, 2.0f); set (d, pMix, 100.0f); set (d, pAutoGain, 0.0f); set (d, pDuck, duck); });
        auto s = noise ((size_t) (sr48 * 3.0), 51, 0.3f);
        for (size_t i = (size_t) (1.5 * sr48); i < s.size(); ++i) s.l[i] = s.r[i] = 0.0f;
        run (*p, s, 512);
        return std::pair { db (rms2 (s, (size_t) (1.0 * sr48), (size_t) (1.5 * sr48))), db (rms2 (s, (size_t) (2.2 * sr48), (size_t) (2.6 * sr48))) };
    };
    const auto off = level (0.0f), on = level (100.0f);
    check ("Duck: the tail steps back while you play, returns in the gaps",
           on.first < off.first - 10.0 && std::abs (on.second - off.second) < 3.0,
           fmt ("playing %.1f dB, gap %.1f dB re no duck", on.first - off.first, on.second - off.second));
}

static void testModeChange()
{
    // The old tail rings out under a fade while the new mode starts: no drop-out, no click
    auto p = make (sr48, 512, [] (ReverbProcessor& d) { wet (d, 0); set (d, pDecay, 4.0f); });
    auto s = noise ((size_t) (sr48 * 4.0), 61, 0.3f);
    const size_t stop = (size_t) sr48, change = (size_t) (1.2 * sr48);
    for (size_t i = stop; i < s.size(); ++i) s.l[i] = s.r[i] = 0.0f;
    run (*p, s, 480, [change] (ReverbProcessor& d, size_t pos) { if (pos >= change) set (d, pMode, 2.0f); });
    const double before = db (rms2 (s, change - 2400, change)), after = db (rms2 (s, change, change + 2400));
    float jump = 0;
    for (size_t i = change - 2400; i < change + 2400; ++i) jump = std::max (jump, std::abs (s.l[i] - s.l[i - 1]));
    float jumpBefore = 0;
    for (size_t i = change - 24000; i < change - 2400; ++i) jumpBefore = std::max (jumpBefore, std::abs (s.l[i] - s.l[i - 1]));
    check ("mode change: the tail rings on, no click", after > before - 3.0 && jump < 2.0f * jumpBefore + 1e-4f,
           fmt ("%.1f dB after re before; step %.3f vs %.3f", after - before, jump, jumpBefore));
    check ("mode change: the new mode takes over", p->getVisualState().mode.load() == 2 && allFinite (s));

    // Quick changes: each one is heard within a tenth of a second, still without a click
    auto q = make (sr48, 480, [] (ReverbProcessor& d) { wet (d, 0); });
    auto n = noise ((size_t) (sr48 * 2.0), 62, 0.3f);
    int heard = 0;
    run (*q, n, 480, [&heard] (ReverbProcessor& d, size_t pos)
    {
        const int want = (int) (pos / 9600) % numModes;   // a new mode every 200 ms
        if (pos % 9600 == 9600 - 4800 && d.getVisualState().mode.load() == (int) d.getParameters().get (pMode)) ++heard;
        set (d, pMode, (float) want);
    });
    check ("quick mode changes: each one takes over within 100 ms", heard >= 9 && allFinite (n) && maxAbs (n) < 2.0f,
           fmt ("%.0f of 10", heard));
}

static void testStability()
{
    bool ok = true;
    std::string where;
    float worst = 0;
    for (int m = 0; m < numModes; ++m)
        for (float air : { 100.0f, -100.0f })
        {
            auto p = make (sr48, 512, [m, air] (ReverbProcessor& d)
            {
                wet (d, m); set (d, pDecay, maxDecaySeconds); set (d, pSize, 100.0f); set (d, pGlow, 100.0f); set (d, pAir, air);
            });
            auto s = noise ((size_t) (sr48 * (quick ? 4.0 : 10.0)), 71, 0.9f);
            run (*p, s, 512, [] (ReverbProcessor& d, size_t pos) { set (d, pFreeze, (pos / 96000) % 2 == 1 ? 1.0f : 0.0f); });
            const float peak = maxAbs (s);
            worst = std::max (worst, peak);
            if (! allFinite (s) || peak > 6.0f) { ok = false; where = modeName (m); }
        }
    check ("extreme settings (decay 30 s, everything full, Freeze on/off), loud input: bounded", ok, fmt ("peak %.2f ", worst) + where);
}

static void testLevels (bool print)
{
    // Default settings, 100 % wet, no auto gain: the tail sits near the input level
    for (int m = 0; m < numModes; ++m)
    {
        auto p = make (sr48, 512, [m] (ReverbProcessor& d) { set (d, pMode, (float) m); set (d, pMix, 100.0f); set (d, pAutoGain, 0.0f); });
        const auto in = pink ((size_t) (sr48 * 4.0), 81, 0.25f);
        auto s = in;
        run (*p, s, 512);
        const double g = db (rms2 (s, (size_t) (2.0 * sr48)) / rms2 (in, (size_t) (2.0 * sr48)));
        if (print) std::printf ("  level %-8s %+.1f dB\n", modeName (m), g);
        check (std::string ("wet level near the input at default settings (") + modeName (m) + ")", g > -10.0 && g < 6.0, fmt ("%+.1f dB", g));
    }
}

static void testSampleRatesAndBlocks()
{
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        auto p = make (sr, 512, [] (ReverbProcessor& d) { set (d, pMix, 100.0f); set (d, pAutoGain, 0.0f); });
        auto in = noise ((size_t) sr * 2, 61, 0.25f);
        auto s = in;
        run (*p, s, 512);
        const double g = db (rms2 (s, (size_t) sr) / rms2 (in, (size_t) sr));
        check (fmt ("sample rate %.0f Hz: finite, level in range", sr), allFinite (s) && g > -12.0 && g < 6.0, fmt ("%.1f dB", g));
    }
    for (int m = 0; m < numModes; ++m)
    {
        auto in = noise (48000, 71, 0.4f);
        auto ref = in;
        const Setup setup = [m] (ReverbProcessor& d) { set (d, pMode, (float) m); set (d, pDuck, 40.0f); };
        { auto p = make (sr48, 512, setup); run (*p, ref, 512); }
        float worst = 0;
        for (int block : { 1, 7, 64, 333, 4096, -1 })
        {
            auto p = make (sr48, block > 0 ? block : 1024, setup);
            auto s = in;
            run (*p, s, block);
            for (size_t i = 0; i < s.size(); ++i) worst = std::max ({ worst, std::abs (s.l[i] - ref.l[i]), std::abs (s.r[i] - ref.r[i]) });
        }
        check (std::string ("block sizes 1..4096 and random give the same result (") + modeName (m) + ")", worst < 1e-5f, fmt ("max diff %.2g", worst));
    }
}

static void testTail()
{
    ReverbProcessor p;
    set (p, pDecay, 5.0f);
    const double t = p.getTailSeconds();
    check ("tail length covers the decay", t >= 5.0 && t < ReverbProcessor::maxTailSeconds, fmt ("%.1f s", t));
    set (p, pFreeze, 1.0f);
    check ("Freeze reports an infinite tail", std::isinf (p.getTailSeconds()));
}

static void testStateAndInstances()
{
    ReverbProcessor a;
    dsp::Random rng (5);
    for (int i = 0; i < numParameters; ++i) a.getParameters().set (i, registry()[i].fromNormalised (rng.nextFloat()));
    const auto text = a.saveState();
    ReverbProcessor b;
    const bool loaded = b.loadState (text);
    bool same = true;
    for (int i = 0; i < numParameters; ++i) same &= std::abs (a.getParameters().get (i) - b.getParameters().get (i)) < 1e-5f;
    check ("state: serialise / deserialise round trip", loaded && same);

    ReverbProcessor c;
    const bool tolerant = c.loadState ("lrc-state 1 lrc.reverb 7\nglow=70\nunknownParam=3\nmix=nan\n");
    check ("state: newer version, unknown and invalid values load safely",
           tolerant && c.getParameters().get (pGlow) == 70.0f && c.getParameters().get (pMix) == 35.0f);
    check ("state: other effect type is rejected", ! c.loadState ("lrc-state 1 lrc.chorus 1\nmix=10\n"));

    auto in1 = noise (48000, 81, 0.4f), in2 = noise (48000, 82, 0.4f);
    auto iso1 = in1, iso2 = in2;
    const Setup s1 = [] (ReverbProcessor& x) { set (x, pMode, 0.0f); };
    const Setup s2 = [] (ReverbProcessor& x) { set (x, pMode, 5.0f); set (x, pGlow, 90.0f); };
    { auto p = make (sr48, 256, s1); run (*p, iso1, 256); }
    { auto p = make (sr48, 256, s2); run (*p, iso2, 256); }
    auto p1 = make (sr48, 256, s1);
    auto p2 = make (sr48, 256, s2);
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
    for (int m = 0; m < numModes; ++m)
    {
        auto p = make (sr48, 512, [m] (ReverbProcessor& d) { set (d, pMode, (float) m); set (d, pMix, 100.0f); set (d, pGlow, 100.0f); });
        auto s = noise (48000, 91, 0.5f);
        for (size_t i = 1000; i < 1010; ++i) { s.l[i] = NAN; s.r[i] = INFINITY; }
        s.l[2000] = -INFINITY; s.r[3000] = 1e30f; s.l[3001] = 1e-40f;
        run (*p, s, 512);
        check (std::string ("NaN / inf / huge / denormal input: finite, bounded output (") + modeName (m) + ")",
               allFinite (s) && maxAbs (s, 3100) < 6.0f, fmt ("peak %.2f", maxAbs (s, 3100)));
    }

    ReverbProcessor q;
    q.getParameters().set (pGlow, NAN);
    q.getParameters().set (pMode, 17.0f);
    q.getParameters().set (pDecay, 100.0f);
    check ("invalid parameter values are clamped to valid values",
           q.getParameters().get (pGlow) == 50.0f && q.getParameters().get (pMode) == 5.0f && q.getParameters().get (pDecay) == maxDecaySeconds);

    auto m = make (sr48, 256, [] (ReverbProcessor& d) { set (d, pMix, 50.0f); });
    Stereo s1 = noise (48000, 92, 0.4f);
    for (size_t pos = 0; pos < s1.size(); pos += 256)
    {
        float* ch[1] = { s1.l.data() + pos };
        m->process (ch, 1, (int) std::min<size_t> (256, s1.size() - pos), {});
    }
    bool finite = true;
    for (float v : s1.l) finite &= std::isfinite (v);
    check ("mono in / mono out processes and stays finite", finite && rms (s1.l) > 0.05);
}

static void testFocusBand()
{
    // A 100 Hz tone below a 1-8 kHz band passes dry and leaves no tail behind it
    auto p = make (sr48, 512, [] (ReverbProcessor& d)
    {
        wet (d, 2); set (d, pBandOn, 1.0f); set (d, pBandLow, 1000.0f); set (d, pBandHigh, 8000.0f);
    });
    auto s = sine ((size_t) (sr48 * 2.0), sr48, 100.0, 0.4f);
    for (size_t i = (size_t) sr48; i < s.size(); ++i) s.l[i] = s.r[i] = 0.0f;
    run (*p, s, 512);
    const double level = db (rms2 (s, 24000, 48000) / (0.4 / std::sqrt (2.0)));
    const double tail = db (rms2 (s, (size_t) (1.2 * sr48), (size_t) (1.6 * sr48)));
    check ("focus band: 100 Hz below a 1-8 kHz band passes, no tail", std::abs (level) < 1.0 && tail < -50.0,
           fmt ("%.2f dB, tail %.1f dB", level, tail));
}

static void testRandomization()
{
    const auto& reg = registry();
    std::vector<float> defaults ((size_t) reg.size());
    for (int i = 0; i < reg.size(); ++i) defaults[(size_t) i] = reg[i].defaultValue;

    bool inRange = true, profileMode = true, deterministic = true, stable = true;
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
                    if (v[(size_t) i] < c.minValue - 1e-3f || v[(size_t) i] > c.maxValue + 1e-3f)
                    {
                        // a shared rule may narrow a range further
                        const bool ruled = (c.id == ids::lowCut || c.id == ids::mix) && v[(size_t) pDecay] > 15.0f;
                        if (! ruled) { inRange = false; where = prof.id + " " + c.id; }
                    }
                }
                else if (std::find (c.choices.begin(), c.choices.end(), (int) v[(size_t) i]) == c.choices.end()) profileMode = false;
            }
            if (v[(size_t) pDecay] > 15.0f && (v[(size_t) pLowCut] < 120.0f - 1e-3f || v[(size_t) pMix] > 70.0f + 1e-3f))
            { inRange = false; where = prof.id + " long-decay rule"; }
            if (v[(size_t) pFreeze] != 0.0f) { inRange = false; where = prof.id + " freeze"; }
            if (seed <= 2)
            {
                auto p = std::make_unique<ReverbProcessor>();
                for (int i = 0; i < reg.size(); ++i) p->getParameters().set (i, v[(size_t) i]);
                p->prepare ({ sr48, 512, 2 });
                auto s = noise (48000, seed, 0.4f);
                run (*p, s, 512);
                stable &= allFinite (s) && maxAbs (s) < 4.0f;
            }
        }
    check ("randomize: values stay inside every profile's ranges and rules", inRange, where);
    check ("randomize: profiles choose only their allowed modes", profileMode);
    check ("randomize: same seed gives the same result", deterministic);
    check ("randomize: 7 profiles with the shared ids", randomizationProfiles().size() == 7 && findProfile ("lush") >= 0 && findProfile ("experimental") >= 0);

    random::RandomizeOptions o; o.seed = 9; o.locked.assign ((size_t) reg.size(), false); o.locked[(size_t) pGlow] = true;
    const auto lockedRun = random::RandomizationEngine::apply (reg, defaults, randomizationProfiles()[6], o);
    check ("randomize: a locked parameter is untouched", lockedRun[(size_t) pGlow] == 50.0f);
    check ("randomize: randomized settings all process stably", stable);
}

static void testPresetsData()
{
    bool ok = true;
    std::string bad;
    std::vector<std::string> categories;
    std::array<int, numModes> perMode {};
    for (auto& p : factoryPresets())
    {
        for (auto& [id, v] : p.values)
        {
            const auto* d = registry().find (id);
            if (d == nullptr || d->clamp (v) != v) { ok = false; bad = std::string (p.name) + " " + id; }
            const std::string s (id);
            if (s == ids::bypass || s == ids::freeze) { ok = false; bad = std::string (p.name) + " " + s; }
            if (s == ids::mode) ++perMode[(size_t) v];
        }
        if (std::find (categories.begin(), categories.end(), p.category) == categories.end()) categories.push_back (p.category);
    }
    bool everyMode = true;
    for (int n : perMode) everyMode &= n >= 2;
    check ("factory presets: at least 15, all ids valid, at least two per mode", ok && everyMode && factoryPresets().size() >= 15,
           fmt ("%.0f presets in %.0f categories", (double) factoryPresets().size(), (double) categories.size()) + (bad.empty() ? "" : " " + bad));
    bool stable = true;
    for (auto& fp : factoryPresets())
    {
        auto p = std::make_unique<ReverbProcessor>();
        for (auto& [id, v] : fp.values) p->getParameters().set (id, v);
        p->prepare ({ sr48, 512, 2 });
        auto s = noise (48000, 7, 0.4f);
        run (*p, s, 512);
        stable &= allFinite (s) && maxAbs (s) < 4.0f;
    }
    check ("factory presets all process stably", stable);
}

static void measureCpu()
{
    for (int m = 0; m < numModes; ++m)
    {
        auto p = make (sr48, 512, [m] (ReverbProcessor& d) { set (d, pMode, (float) m); set (d, pDuck, 30.0f); });
        auto s = noise (48000 * 10, 3, 0.3f);
        const auto t0 = std::chrono::steady_clock::now();
        run (*p, s, 512);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  CPU %-8s %.2f%% of one core at 48 kHz stereo (%.3f s for 10 s)\n", modeName (m), secs / 10.0 * 100.0, secs);
    }
}

int main (int argc, char** argv)
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);
    bool levels = false;
    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp (argv[i], "--quick") == 0) quick = true;
        if (std::strcmp (argv[i], "--levels") == 0) levels = true;
    }

    testSilenceAndMixZero();
    testDecayAndAir();
    testStereo();
    testShimmer();
    testBloom();
    testCloud();
    testChorale();
    testSwell();
    testEcho();
    testFreeze();
    testDuck();
    testModeChange();
    testStability();
    testLevels (levels);
    testSampleRatesAndBlocks();
    testTail();
    testStateAndInstances();
    testInvalidInput();
    testFocusBand();
    testRandomization();
    testPresetsData();
    measureCpu();

    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
