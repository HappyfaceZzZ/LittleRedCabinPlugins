// Saturator (Brasa) DSP tests. Plain C++ against the EffectModule (no JUCE, no plugin
// wrapper), so they test exactly the code a FLORA host would run.
//
// Usage: SaturatorDspTest [--quick] [--levels]

#include "Effects/Saturator/SaturatorProcessor.h"
#include "Effects/Saturator/SaturatorRandomizer.h"
#include "Effects/Saturator/SaturatorPresets.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <functional>
#include <vector>

using namespace lrc;
using namespace lrc::saturator;

namespace
{
    int failures = 0, checks = 0;
    bool quick = false;
    constexpr double piD = 3.14159265358979323846;
    constexpr int latency = dsp::Oversampler4x::latency;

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

    float maxCurvature (const std::vector<float>& x, size_t from = 2, size_t to = SIZE_MAX)
    {
        float m = 0;
        for (size_t i = std::max<size_t> (2, from); i < std::min (to, x.size()); ++i)
            m = std::max (m, std::abs (x[i] - 2.0f * x[i - 1] + x[i - 2]));
        return m;
    }

    double rms (const std::vector<float>& x, size_t from = 0, size_t to = SIZE_MAX)
    {
        double s = 0; size_t n = 0;
        for (size_t i = from; i < std::min (to, x.size()); ++i) { s += (double) x[i] * x[i]; ++n; }
        return n ? std::sqrt (s / (double) n) : 0.0;
    }
    double peak (const std::vector<float>& x, size_t from = 0, size_t to = SIZE_MAX)
    {
        double m = 0;
        for (size_t i = from; i < std::min (to, x.size()); ++i) m = std::max (m, (double) std::abs (x[i]));
        return m;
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

    using Setup = std::function<void (SaturatorProcessor&)>;
    void set (SaturatorProcessor& p, int index, float v) { p.getParameters().set (index, v); }
    const char* typeName (int t)
    {
        static const char* names[] { "Tape", "Tube", "Iron", "Clip", "Phone", "Saw" };
        return names[std::clamp (t, 0, numTypes - 1)];
    }

    // 100 % wet, no auto gain: the sound of the type itself
    void wet (SaturatorProcessor& p, int type, float drive)
    {
        set (p, pType, (float) type); set (p, pDrive, drive); set (p, pMix, 100.0f); set (p, pAutoGain, 0.0f);
    }

    std::unique_ptr<SaturatorProcessor> make (double sr, int block, const Setup& setup = {})
    {
        auto p = std::make_unique<SaturatorProcessor>();
        if (setup) setup (*p);
        p->prepare ({ sr, block, 2 });   // prepare/reset after setting params: smoothers start at target
        return p;
    }

    void run (SaturatorProcessor& p, Stereo& s, int block,
              const std::function<void (SaturatorProcessor&, size_t)>& perBlock = {})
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

    // Harmonic amplitudes of a periodic signal: x[from .. from + n), with an integer
    // number of periods of `hz` in n samples. h[k] = amplitude of harmonic k (h[0] unused).
    std::vector<double> harmonics (const std::vector<float>& x, size_t from, size_t n, double sr, double hz, int count = 15)
    {
        std::vector<double> h ((size_t) count + 1, 0.0);
        for (int k = 1; k <= count; ++k)
        {
            if (k * hz >= sr * 0.5) break;
            double re = 0, im = 0;
            const double w = 2.0 * piD * k * hz / sr;
            for (size_t i = 0; i < n; ++i) { re += x[from + i] * std::cos (w * (double) i); im += x[from + i] * std::sin (w * (double) i); }
            h[(size_t) k] = 2.0 * std::sqrt (re * re + im * im) / (double) n;
        }
        return h;
    }
    double thd (const std::vector<double>& h)
    {
        double s = 0;
        for (size_t k = 2; k < h.size(); ++k) s += h[k] * h[k];
        return std::sqrt (s) / std::max (1e-12, h[1]);
    }
    // Share of the harmonic energy (H2..) in the even harmonics, 0..1
    double evenShare (const std::vector<double>& h)
    {
        double e = 0, all = 0;
        for (size_t k = 2; k < h.size(); ++k) { all += h[k] * h[k]; if (k % 2 == 0) e += h[k] * h[k]; }
        return all > 0 ? e / all : 0.0;
    }

    // Harmonic analysis of a sine through a processor (steady state, after 0.5 s)
    std::vector<double> sineHarmonics (const Setup& setup, double hz, float amp, double sr = 48000.0)
    {
        auto p = make (sr, 512, setup);
        auto s = sine ((size_t) sr, sr, hz, amp);
        run (*p, s, 512);
        return harmonics (s.l, (size_t) (sr * 0.5), (size_t) (sr * 0.4), sr, hz);
    }

    constexpr float clickThreshold = 0.01f;
}

// ---------------------------------------------------------------------------------------

static void testOversampler()
{
    // Linear processing in between: the round trip is the input delayed by `latency`
    for (double hz : { 100.0, 1000.0, 10000.0, 16000.0 })
    {
        dsp::Oversampler4x os;
        os.reset();
        const size_t n = 9600;
        std::vector<float> in (n), out (n);
        for (size_t i = 0; i < n; ++i) in[i] = 0.5f * (float) std::sin (2.0 * piD * hz * (double) i / 48000.0);
        for (size_t i = 0; i < n; ++i) { float four[4]; os.up (in[i], four); out[i] = os.down (four); }
        double err = 0, ref = 0;
        for (size_t i = 2000; i < n; ++i) { const double d = out[i] - in[i - latency]; err += d * d; ref += (double) in[i - latency] * in[i - latency]; }
        const double e = db (std::sqrt (err / ref));
        check (fmt ("oversampler: %.0f Hz comes back as the input delayed by the latency", hz),
               e < (hz > 12000.0 ? -20.0 : -50.0), fmt ("error %.1f dB", e));
    }

    // An impulse comes back centred on the latency, symmetric (linear phase)
    {
        dsp::Oversampler4x os;
        os.reset();
        std::vector<float> out (128);
        for (size_t i = 0; i < out.size(); ++i) { float four[4]; os.up (i == 0 ? 1.0f : 0.0f, four); out[i] = os.down (four); }
        size_t best = 0;
        for (size_t i = 0; i < out.size(); ++i) if (std::abs (out[i]) > std::abs (out[best])) best = i;
        float asym = 0;
        for (int k = 1; k < 20; ++k) asym = std::max (asym, std::abs (out[(size_t) (latency + k)] - out[(size_t) (latency - k)]));
        check ("oversampler: impulse peaks at the reported latency, symmetric (linear phase)",
               best == (size_t) latency && asym < 1e-5f, fmt ("peak at %.0f, asymmetry %.2g", (double) best, asym));
    }

    SaturatorProcessor p;
    check ("latency reported to the host", p.getLatencySamples() == latency, fmt ("%.0f samples", latency));
}

static void testSilenceAndMixZero()
{
    for (int t = 0; t < numTypes; ++t)
    {
        auto p = make (48000, 512, [t] (SaturatorProcessor& d) { set (d, pType, (float) t); set (d, pDrive, 100.0f); set (d, pBias, 100.0f); });
        Stereo s (48000);
        run (*p, s, 512);
        check (std::string ("silence in, silence out (") + typeName (t) + ", full drive and bias)", maxAbs (s) == 0.0f);
    }

    // Mix 0: the input, delayed by the latency, bit for bit (auto gain on or off)
    for (float ag : { 0.0f, 1.0f })
    {
        auto p = make (48000, 512, [ag] (SaturatorProcessor& d) { set (d, pMix, 0.0f); set (d, pAutoGain, ag); set (d, pDrive, 90.0f); });
        auto in = noise (48000, 3, 0.5f);
        auto s = in;
        run (*p, s, 512);
        bool exact = true;
        for (size_t i = 0; i < s.size(); ++i)
            exact &= s.l[i] == (i >= (size_t) latency ? in.l[i - latency] : 0.0f) && s.r[i] == (i >= (size_t) latency ? in.r[i - latency] : 0.0f);
        check (ag > 0 ? "Mix 0 % with auto gain: exactly the input, delayed by the latency"
                      : "Mix 0 %: exactly the input, delayed by the latency", exact);
    }

    // Dry and wet line up: Clip below its knee is linear, so 50 % mix has no comb filter
    {
        auto p = make (48000, 512, [] (SaturatorProcessor& d) { wet (d, 3, 0.0f); set (d, pMix, 50.0f); });
        // tones across the band (the oversampler's top octave and the 5 Hz offset filter aside)
        Stereo in (48000);
        for (size_t i = 0; i < in.size(); ++i)
            for (double hz : { 500.0, 2000.0, 8000.0 })
                in.l[i] = in.r[i] = in.l[i] + 0.01f * (float) std::sin (2.0 * piD * hz * (double) i / 48000.0);
        auto s = in;
        run (*p, s, 512);
        // the output must be a scaled, delayed copy: compare against the best gain
        double num = 0, den = 0;
        for (size_t i = 24000; i < s.size(); ++i) { num += (double) s.l[i] * in.l[i - latency]; den += (double) in.l[i - latency] * in.l[i - latency]; }
        const double g = num / den;
        double err = 0;
        for (size_t i = 24000; i < s.size(); ++i) { const double d = s.l[i] - g * in.l[i - latency]; err += d * d; }
        const double e = db (std::sqrt (err / den) / g);
        check ("dry and wet are aligned: 50 % mix of a linear wet has no comb filter", e < -35.0, fmt ("residual %.1f dB", e));
    }
}

static void testTypes()
{
    // Tube: even harmonics; the symmetric types: odd harmonics only (Bias 0)
    {
        const auto h = sineHarmonics ([] (SaturatorProcessor& d) { wet (d, 1, 50.0f); }, 1000.0, 0.25f);
        check ("Tube: warm even harmonics (H2 share of the distortion)", evenShare (h) > 0.3,
               fmt ("even %.0f %%, THD %.1f %%", evenShare (h) * 100, thd (h) * 100));
    }
    for (int t : { 0, 2, 3 })
    {
        const auto h = sineHarmonics ([t] (SaturatorProcessor& d) { wet (d, t, 60.0f); }, 1000.0, 0.25f);
        check (std::string (typeName (t)) + ": symmetric, odd harmonics (Bias 0)", evenShare (h) < 0.02 && thd (h) > 0.005,
               fmt ("even %.1f %%, THD %.1f %%", evenShare (h) * 100, thd (h) * 100));
    }
    // Bias adds even harmonics to a symmetric type
    {
        const auto h = sineHarmonics ([] (SaturatorProcessor& d) { wet (d, 0, 60.0f); set (d, pBias, 100.0f); }, 1000.0, 0.25f);
        check ("Bias 100 %: Tape gets even harmonics", evenShare (h) > 0.15, fmt ("even %.0f %%", evenShare (h) * 100));
    }
    // Iron: the lows saturate first
    {
        const auto lo = sineHarmonics ([] (SaturatorProcessor& d) { wet (d, 2, 50.0f); }, 100.0, 0.2f);
        const auto mid = sineHarmonics ([] (SaturatorProcessor& d) { wet (d, 2, 50.0f); }, 1000.0, 0.2f);
        check ("Iron: 100 Hz saturates far more than 1 kHz", thd (lo) > 3.0 * thd (mid),
               fmt ("THD %.2f %% vs %.2f %%", thd (lo) * 100, thd (mid) * 100));
    }
    // Tape: the top saturates first (pre-emphasis)
    {
        const auto mid = sineHarmonics ([] (SaturatorProcessor& d) { wet (d, 0, 50.0f); }, 1000.0, 0.2f);
        const auto hi = sineHarmonics ([] (SaturatorProcessor& d) { wet (d, 0, 50.0f); }, 4800.0, 0.2f);
        check ("Tape: 4.8 kHz saturates more than 1 kHz (the top is tamed)", thd (hi) > 1.5 * thd (mid),
               fmt ("THD %.2f %% vs %.2f %%", thd (hi) * 100, thd (mid) * 100));
    }
    // Phone: a narrow band
    {
        auto level = [] (double hz)
        {
            auto p = make (48000, 512, [] (SaturatorProcessor& d) { wet (d, 4, 0.0f); });
            auto s = sine (48000, 48000.0, hz, 0.01f);
            run (*p, s, 512);
            return rms (s.l, 24000) / (0.01 / std::sqrt (2.0));
        };
        const double mid = level (1500.0), low = level (100.0), high = level (9000.0);
        check ("Phone: 100 Hz and 9 kHz at least 25 dB below 1.5 kHz", db (low / mid) < -25.0 && db (high / mid) < -25.0,
               fmt ("100 Hz %.1f dB, 9 kHz %.1f dB", db (low / mid), db (high / mid)));
    }
    // Saw: a nearly square wave with big lows and upper mids around a scooped middle
    {
        const auto h = sineHarmonics ([] (SaturatorProcessor& d) { wet (d, 5, 80.0f); }, 200.0, 0.1f);
        check ("Saw: fuzz (THD above 30 %)", thd (h) > 0.3, fmt ("THD %.0f %%", thd (h) * 100));
        auto level = [] (double hz)
        {
            auto p = make (48000, 512, [] (SaturatorProcessor& d) { wet (d, 5, 0.0f); });
            auto s = sine (48000, 48000.0, hz, 0.001f);
            run (*p, s, 512);
            return rms (s.l, 24000);
        };
        const double l = level (100.0), m = level (500.0), u = level (1400.0);
        check ("Saw: lows and upper mids louder than the scooped middle", db (l / m) > 10.0 && db (u / m) > 10.0,
               fmt ("100 Hz %+.1f dB, 1.4 kHz %+.1f dB over 500 Hz", db (l / m), db (u / m)));
    }
    // Clip: the curve the display draws is the curve the DSP runs
    {
        double worst = 0;
        for (float amp : { 0.05f, 0.3f, 0.8f })
        {
            auto p = make (48000, 512, [] (SaturatorProcessor& d) { wet (d, 3, 70.0f); });
            auto s = sine (48000, 48000.0, 200.0, amp);
            run (*p, s, 512);
            const double expected = transferCurve (SatType::clip, 0.7f, 0.0f, amp);
            worst = std::max (worst, std::abs (db (peak (s.l, 24000) / expected)));
        }
        check ("display curve matches the DSP (Clip, peak level within 0.5 dB)", worst < 0.5, fmt ("worst %.2f dB", worst));
    }
}

static void testAliasing()
{
    // A 3.5 kHz sine driven hard: the harmonics above Nyquist must not fold back loudly
    for (int t : { 0, 3, 5 })
    {
        auto p = make (48000, 512, [t] (SaturatorProcessor& d) { wet (d, t, 80.0f); });
        auto s = sine (14400, 48000.0, 3500.0, 0.5f);
        run (*p, s, 512);
        const size_t n = 4800, from = 9600;
        double harm = 0, inharm = 0;
        for (size_t bin = 1; bin < n / 2; ++bin)
        {
            double re = 0, im = 0;
            const double w = 2.0 * piD * (double) bin / (double) n;
            for (size_t i = 0; i < n; ++i) { re += s.l[from + i] * std::cos (w * (double) i); im += s.l[from + i] * std::sin (w * (double) i); }
            const double pwr = re * re + im * im;
            // aliasing that lands in the audible band (the half-band's top-octave
            // transition above 19 kHz is left out)
            if (bin % 350 == 0) harm += pwr; else if (bin * 10 <= 18000) inharm += pwr;
        }
        const double a = 10.0 * std::log10 (std::max (1e-30, inharm / harm));
        check (std::string ("aliasing below 18 kHz of a hard-driven 3.5 kHz sine stays low (") + typeName (t) + ")", a < -45.0, fmt ("%.1f dBc", a));
    }
}

static void testTubeSag()
{
    // After a loud burst the tube's gain is lower, and recovers within a few hundred ms
    auto p = make (48000, 512, [] (SaturatorProcessor& d) { wet (d, 1, 60.0f); });
    Stereo s (48000);
    for (size_t i = 0; i < s.size(); ++i)
    {
        const float a = i < 9600 ? 0.8f : 0.05f;
        s.l[i] = s.r[i] = a * (float) std::sin (2.0 * piD * 1000.0 * (double) i / 48000.0);
    }
    run (*p, s, 512);
    const size_t after = 9600 + latency + 96;
    const double right = harmonics (s.l, after, 480, 48000.0, 1000.0, 1)[1];          // just after the burst
    const double later = harmonics (s.l, after + 24000, 4800, 48000.0, 1000.0, 1)[1];  // half a second later
    const double d = db (right / later);
    check ("Tube: the gain sags after a loud part and recovers (breathes)", d < -0.5 && d > -6.0, fmt ("%.1f dB right after", d));

    // The asymmetric curve's offset settles without a loud thump
    double offset = 0;
    for (size_t i = after; i + 48 < after + 4800; i += 48)
    {
        double sum = 0;
        for (size_t k = 0; k < 48; ++k) sum += s.l[i + k];   // one 1 kHz period: the tone averages out
        offset = std::max (offset, std::abs (sum / 48.0));
    }
    check ("Tube: no thump after a loud part (offset below -30 dBFS)", db (offset) < -30.0, fmt ("%.1f dBFS", db (offset)));
}

static void testDynamics()
{
    // Drum-like hits: level of the attack (first 10 ms) over the body (60..120 ms)
    auto contrast = [] (float dyn)
    {
        auto p = make (48000, 512, [dyn] (SaturatorProcessor& d) { wet (d, 0, 80.0f); set (d, pDynamics, dyn); });
        auto s = noise (48000 * 2, 9, 0.5f);
        for (size_t i = 0; i < s.size(); ++i)
        {
            const double env = std::exp (-(double) (i % 12000) / 1500.0);
            s.l[i] *= (float) env; s.r[i] *= (float) env;
        }
        run (*p, s, 512);
        double head = 0, body = 0;
        for (size_t hit = 24000; hit + 12000 <= s.size(); hit += 12000)
        {
            head += rms (s.l, hit + latency, hit + latency + 480);
            body += rms (s.l, hit + latency + 2880, hit + latency + 5760);
        }
        return db (head / body);
    };
    const double squash = contrast (-100.0f), neutral = contrast (0.0f), punch = contrast (100.0f);
    check ("Dynamics right brings the attacks back out", punch > neutral + 3.0, fmt ("attack over body %.1f vs %.1f dB", punch, neutral));
    check ("Dynamics left squashes: the body comes up to the attack", squash < neutral - 2.0, fmt ("attack over body %.1f vs %.1f dB", squash, neutral));
}

static void testToneAndCuts()
{
    auto level = [] (const Setup& setup, double hz)
    {
        auto p = make (48000, 512, setup);
        auto s = sine (48000, 48000.0, hz, 0.005f);
        run (*p, s, 512);
        return rms (s.l, 24000);
    };
    const auto bright = [] (SaturatorProcessor& d) { wet (d, 3, 0.0f); set (d, pTone, 100.0f); };
    const auto dark = [] (SaturatorProcessor& d) { wet (d, 3, 0.0f); set (d, pTone, -100.0f); };
    const double b = db (level (bright, 8000.0) / level (bright, 150.0)), k = db (level (dark, 8000.0) / level (dark, 150.0));
    check ("Tone tilts: right brighter, left darker (about +-8 dB 150 Hz vs 8 kHz)", b > 6.0 && k < -6.0, fmt ("%+.1f / %+.1f dB", b, k));

    const auto lowCut = [] (SaturatorProcessor& d) { wet (d, 3, 0.0f); set (d, pLowCut, 500.0f); };
    const auto open = [] (SaturatorProcessor& d) { wet (d, 3, 0.0f); };
    check ("Low Cut 500 Hz: 100 Hz down by more than 20 dB", db (level (lowCut, 100.0) / level (open, 100.0)) < -20.0,
           fmt ("%.1f dB", db (level (lowCut, 100.0) / level (open, 100.0))));
    const auto highCut = [] (SaturatorProcessor& d) { wet (d, 3, 0.0f); set (d, pHighCut, 2000.0f); };
    check ("High Cut 2 kHz: 10 kHz down by more than 20 dB", db (level (highCut, 10000.0) / level (open, 10000.0)) < -20.0,
           fmt ("%.1f dB", db (level (highCut, 10000.0) / level (open, 10000.0))));
    check ("Low Cut 20 Hz and High Cut 20 kHz are off (no change at 40 Hz / 15 kHz)",
           std::abs (db (level ([] (SaturatorProcessor& d) { wet (d, 3, 0.0f); set (d, pLowCut, 20.0f); }, 40.0) / level (open, 40.0))) < 0.01
           && std::abs (db (level ([] (SaturatorProcessor& d) { wet (d, 3, 0.0f); set (d, pHighCut, 20000.0f); }, 15000.0) / level (open, 15000.0))) < 0.01);
}

static void testClickFree()
{
    // Type changes crossfade: never sharper than the steadier of the two sounds
    const size_t n = 48000;
    for (int a = 0; a < numTypes; ++a)
    {
        const int b = (a + 1) % numTypes;
        auto steady = [&] (int t)
        {
            auto p = make (48000, 256, [t] (SaturatorProcessor& d) { wet (d, t, 50.0f); });
            auto s = sine (n, 48000.0, 220.0, 0.3f);
            run (*p, s, 256);
            return maxCurvature (s.l, 12000);
        };
        const float limit = std::max (steady (a), steady (b)) * 1.25f + clickThreshold;
        auto p = make (48000, 256, [a] (SaturatorProcessor& d) { wet (d, a, 50.0f); });
        auto s = sine (n, 48000.0, 220.0, 0.3f);
        run (*p, s, 256, [b] (SaturatorProcessor& d, size_t pos) { if (pos == 24064) set (d, pType, (float) b); });
        const float c = maxCurvature (s.l, 12000);
        check (std::string ("type change ") + typeName (a) + " -> " + typeName (b) + " is click-free", c < limit, fmt ("%.4f (limit %.4f)", c, limit));
    }
    // Knob jumps are smoothed
    {
        auto steady = make (48000, 256, [] (SaturatorProcessor& d)
        {
            wet (d, 1, 100.0f); set (d, pTone, 100.0f); set (d, pDynamics, 100.0f); set (d, pBias, 100.0f);
            set (d, pLowCut, 400.0f); set (d, pHighCut, 3000.0f); set (d, pMix, 50.0f);
        });
        auto ref = sine (n, 48000.0, 220.0, 0.3f);
        run (*steady, ref, 256);
        const float limit = maxCurvature (ref.l, 12000) * 1.25f + clickThreshold;
        auto p = make (48000, 256, [] (SaturatorProcessor& d) { wet (d, 1, 0.0f); });
        auto s = sine (n, 48000.0, 220.0, 0.3f);
        run (*p, s, 256, [] (SaturatorProcessor& d, size_t pos)
        {
            if (pos == 24064) { set (d, pDrive, 100.0f); set (d, pTone, 100.0f); set (d, pDynamics, 100.0f); set (d, pBias, 100.0f);
                                set (d, pLowCut, 400.0f); set (d, pHighCut, 3000.0f); set (d, pMix, 50.0f); }
        });
        const float c = maxCurvature (s.l, 12000);
        check ("all knobs jumping at once is click-free", c < limit, fmt ("%.4f (limit %.4f)", c, limit));
    }
}

static void testLevels (bool print)
{
    // With auto gain off, the level stays in a usable range at every drive
    double worst = 0;
    std::string where;
    for (int t = 0; t < numTypes; ++t)
    {
        if (print) std::printf ("  level %-6s", typeName (t));
        for (float drive : { 0.0f, 35.0f, 70.0f, 100.0f })
        {
            auto p = make (48000, 512, [t, drive] (SaturatorProcessor& d) { wet (d, t, drive); });
            auto in = pink (48000 * 2, 11, 0.125f);   // about -18 dBFS RMS
            auto s = in;
            run (*p, s, 512);
            const double g = db (rms (s.l, 48000) / rms (in.l, 48000));
            if (print) std::printf ("  %3.0f%% %+5.1f dB", drive, g);
            if (std::abs (g) > worst) { worst = std::abs (g); where = std::string (typeName (t)) + fmt (" %.0f%%", drive); }
        }
        if (print) std::printf ("\n");
    }
    check ("level without auto gain stays within 6 dB of the input at every drive (pink, -18 dBFS)", worst < 6.0,
           fmt ("worst %.1f dB", worst) + " " + where);

    // With auto gain on, the output matches the input
    double worstAuto = 0;
    for (int t = 0; t < numTypes; ++t)
    {
        auto p = make (48000, 512, [t] (SaturatorProcessor& d) { set (d, pType, (float) t); set (d, pDrive, 80.0f); });
        auto in = pink (48000 * 8, 12, 0.125f);
        auto s = in;
        run (*p, s, 512);
        const double g = db (rms (s.l, 48000 * 4) / rms (in.l, 48000 * 4));
        worstAuto = std::max (worstAuto, std::abs (g));
    }
    check ("auto gain keeps every type at drive 80 % near the input level", worstAuto < 1.5, fmt ("worst %.2f dB", worstAuto));
}

static void testSampleRatesAndBlocks()
{
    for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        auto p = make (sr, 512, [] (SaturatorProcessor& d) { set (d, pType, 5.0f); set (d, pDrive, 80.0f); });
        auto in = noise ((size_t) sr * 2, 61, 0.25f);
        auto s = in;
        run (*p, s, 512);
        const double g = db (rms (s.l, (size_t) sr) / rms (in.l, (size_t) sr));
        check (fmt ("sample rate %.0f Hz: finite, level near the input with auto gain", sr), allFinite (s) && std::abs (g) < 2.0, fmt ("%.2f dB", g));
    }
    for (int t = 0; t < numTypes; ++t)
    {
        auto in = noise (48000, 71, 0.4f);
        auto ref = in;
        { auto p = make (48000, 512, [t] (SaturatorProcessor& d) { set (d, pType, (float) t); set (d, pDynamics, 50.0f); }); run (*p, ref, 512); }
        float worst = 0;
        for (int block : { 1, 7, 64, 333, 4096, -1 })
        {
            auto p = make (48000, block > 0 ? block : 1024, [t] (SaturatorProcessor& d) { set (d, pType, (float) t); set (d, pDynamics, 50.0f); });
            auto s = in;
            run (*p, s, block);
            for (size_t i = 0; i < s.size(); ++i) worst = std::max ({ worst, std::abs (s.l[i] - ref.l[i]), std::abs (s.r[i] - ref.r[i]) });
        }
        check (std::string ("block sizes 1..4096 and random give the same result (") + typeName (t) + ")", worst < 1e-4f, fmt ("max diff %.2g", worst));
    }
}

static void testStateAndInstances()
{
    SaturatorProcessor a;
    dsp::Random rng (5);
    for (int i = 0; i < numParameters; ++i) a.getParameters().set (i, registry()[i].fromNormalised (rng.nextFloat()));
    const auto text = a.saveState();
    SaturatorProcessor b;
    const bool loaded = b.loadState (text);
    bool same = true;
    for (int i = 0; i < numParameters; ++i) same &= std::abs (a.getParameters().get (i) - b.getParameters().get (i)) < 1e-5f;
    check ("state: serialise / deserialise round trip", loaded && same);

    SaturatorProcessor c;
    const bool tolerant = c.loadState ("lrc-state 1 lrc.saturator 7\ndrive=70\nunknownParam=3\nmix=nan\n");
    check ("state: newer version, unknown and invalid values load safely",
           tolerant && c.getParameters().get (pDrive) == 70.0f && c.getParameters().get (pMix) == 100.0f);
    check ("state: other effect type is rejected", ! c.loadState ("lrc-state 1 lrc.chorus 1\nmix=10\n"));

    auto in1 = noise (48000, 81, 0.4f), in2 = noise (48000, 82, 0.4f);
    auto iso1 = in1, iso2 = in2;
    const Setup s1 = [] (SaturatorProcessor& x) { set (x, pType, 1.0f); };
    const Setup s2 = [] (SaturatorProcessor& x) { set (x, pType, 5.0f); set (x, pDynamics, -50.0f); };
    { auto p = make (48000, 256, s1); run (*p, iso1, 256); }
    { auto p = make (48000, 256, s2); run (*p, iso2, 256); }
    auto p1 = make (48000, 256, s1);
    auto p2 = make (48000, 256, s2);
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
    for (int t = 0; t < numTypes; ++t)
    {
        auto p = make (48000, 512, [t] (SaturatorProcessor& d) { set (d, pType, (float) t); set (d, pDrive, 100.0f); set (d, pDynamics, 100.0f); });
        auto s = noise (48000, 91, 0.5f);
        for (size_t i = 1000; i < 1010; ++i) { s.l[i] = NAN; s.r[i] = INFINITY; }
        s.l[2000] = -INFINITY; s.r[3000] = 1e30f; s.l[3001] = 1e-40f;
        run (*p, s, 512);
        check (std::string ("NaN / inf / huge / denormal input: finite, bounded output (") + typeName (t) + ")",
               allFinite (s) && maxAbs (s, 3100) < 4.0f, fmt ("peak %.2f", maxAbs (s, 3100)));
    }

    SaturatorProcessor q;
    q.getParameters().set (pDrive, NAN);
    q.getParameters().set (pType, 17.0f);
    q.getParameters().set (pMix, -50.0f);
    check ("invalid parameter values are clamped to valid values",
           q.getParameters().get (pDrive) == 35.0f && q.getParameters().get (pType) == 5.0f && q.getParameters().get (pMix) == 0.0f);

    auto m = make (48000, 256);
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
    // A 100 Hz tone below a 1-8 kHz band passes clean (only the band is saturated)
    auto p = make (48000, 512, [] (SaturatorProcessor& d)
    {
        wet (d, 5, 100.0f); set (d, pBandOn, 1.0f); set (d, pBandLow, 1000.0f); set (d, pBandHigh, 8000.0f);
    });
    auto s = sine (48000, 48000.0, 100.0, 0.4f);
    run (*p, s, 512);
    const auto h = harmonics (s.l, 24000, 19200, 48000.0, 100.0);
    check ("focus band: 100 Hz below a 1-8 kHz band is not distorted", thd (h) < 0.01, fmt ("THD %.2f %%", thd (h) * 100));
}

static void testRandomization()
{
    const auto& reg = registry();
    std::vector<float> defaults ((size_t) reg.size());
    for (int i = 0; i < reg.size(); ++i) defaults[(size_t) i] = reg[i].defaultValue;

    bool inRange = true, profileType = true, deterministic = true, stable = true;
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
                    if (v[(size_t) i] < c.minValue - 1e-3f || v[(size_t) i] > c.maxValue + 1e-3f) { inRange = false; where = prof.id + " " + c.id; }
                }
                else if (std::find (c.choices.begin(), c.choices.end(), (int) v[(size_t) i]) == c.choices.end()) profileType = false;
            }
            if (v[(size_t) pDrive] > 85.0f && v[(size_t) pDynamics] < -60.0f - 1e-3f) { inRange = false; where = prof.id + " dynamics rule"; }
            if (seed <= 3)
            {
                auto p = std::make_unique<SaturatorProcessor>();
                for (int i = 0; i < reg.size(); ++i) p->getParameters().set (i, v[(size_t) i]);
                p->prepare ({ 48000, 512, 2 });
                auto s = noise (48000, seed, 0.4f);
                run (*p, s, 512);
                stable &= allFinite (s) && maxAbs (s) < 4.0f;
            }
        }
    check ("randomize: values stay inside every profile's ranges and rules", inRange, where);
    check ("randomize: profiles choose only their allowed types", profileType);
    check ("randomize: same seed gives the same result", deterministic);
    check ("randomize: 7 profiles with the shared ids", randomizationProfiles().size() == 7 && findProfile ("lush") >= 0 && findProfile ("experimental") >= 0);

    random::RandomizeOptions o; o.seed = 9; o.locked.assign ((size_t) reg.size(), false); o.locked[(size_t) pDrive] = true;
    const auto lockedRun = random::RandomizationEngine::apply (reg, defaults, randomizationProfiles()[6], o);
    check ("randomize: a locked parameter is untouched", lockedRun[(size_t) pDrive] == 35.0f);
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
            if (std::string (id) == ids::bypass) { ok = false; bad = std::string (p.name) + " bypass"; }
        }
        if (std::find (categories.begin(), categories.end(), p.category) == categories.end()) categories.push_back (p.category);
    }
    check ("factory presets: at least 15, all ids valid and values in range", ok && factoryPresets().size() >= 15,
           fmt ("%.0f presets in %.0f categories", (double) factoryPresets().size(), (double) categories.size()) + (bad.empty() ? "" : " " + bad));
    bool stable = true;
    for (auto& fp : factoryPresets())
    {
        auto p = std::make_unique<SaturatorProcessor>();
        for (auto& [id, v] : fp.values) p->getParameters().set (id, v);
        p->prepare ({ 48000, 512, 2 });
        auto s = noise (48000, 7, 0.4f);
        run (*p, s, 512);
        stable &= allFinite (s) && maxAbs (s) < 4.0f;
    }
    check ("factory presets all process stably", stable);
}

static void measureCpu()
{
    for (int t = 0; t < numTypes; ++t)
    {
        auto p = make (48000, 512, [t] (SaturatorProcessor& d) { set (d, pType, (float) t); set (d, pDynamics, 50.0f); });
        auto s = noise (48000 * 10, 3, 0.3f);
        const auto t0 = std::chrono::steady_clock::now();
        run (*p, s, 512);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  CPU %-6s %.2f%% of one core at 48 kHz stereo (%.3f s for 10 s)\n", typeName (t), secs / 10.0 * 100.0, secs);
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

    testOversampler();
    testSilenceAndMixZero();
    testTypes();
    testAliasing();
    testTubeSag();
    testDynamics();
    testToneAndCuts();
    testClickFree();
    testLevels (levels);
    testSampleRatesAndBlocks();
    testStateAndInstances();
    testInvalidInput();
    testFocusBand();
    testRandomization();
    testPresetsData();
    measureCpu();

    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
