"""Analyse LrcMeasure --tones recordings of a saturator (input, left out, right out).

The --tones signal is 3 x 7 sine steps (100 Hz, 1 kHz, 5 kHz at -36..0 dBFS, 0.5 s on and
0.1 s off each), then a 1 kHz level jump -24 / -6 / -24 dBFS of 1 s each. For every step:

  gain    level of the fundamental out vs in, dB
  thd     total harmonic distortion (H2..H15 below 22 kHz), % of the fundamental
  even    share of the harmonic power in even harmonics, % (tube-like asymmetry is high)
  h2..h5  single harmonics in dB below the fundamental
  inharm  power that is neither the fundamental nor a harmonic (aliasing, noise), dBc

The jump shows whether the gain follows the level instantly (static curve) or moves after
it (an envelope: compression / sag): fundamental gain 5, 20, 100 and 500 ms after each jump.

Usage: python tools/measure_sat.py [--summary] file.wav [file.wav ...]
--summary prints one line per file: small-signal gain at 1 kHz and the response at 100 Hz /
5 kHz relative to it, THD at 1 kHz -18 / -6 / 0 dBFS, even share at -18, the 1 kHz gain drop
from -36 to 0 dBFS (how hard it limits), inharmonic power at 5 kHz 0 dBFS, and how far the
gain still moves between 5 and 500 ms after the -24 -> -6 jump (0 = static curve).
"""
import sys
import numpy as np
from scipy.io import wavfile
from scipy.signal.windows import blackmanharris

SR = 48000
FREQS = (100.0, 1000.0, 5000.0)
LEVELS = tuple(range(-36, 1, 6))
STEP, ON = 0.6, 0.5


def tone_power(spec, freqs, f, width=4):
    k = int(round(f / (freqs[1] - freqs[0])))
    lo, hi = max(k - width, 0), min(k + width + 1, len(spec))
    return float(np.sum(spec[lo:hi])), (lo, hi)


def analyse_step(x, y, f):
    n = 16384
    win = blackmanharris(n)
    X = np.abs(np.fft.rfft(x[:n] * win)) ** 2
    Y = np.abs(np.fft.rfft(y[:n] * win)) ** 2
    freqs = np.fft.rfftfreq(n, 1.0 / SR)
    pin, _ = tone_power(X, freqs, f)
    pf, band = tone_power(Y, freqs, f)
    used = np.zeros(len(Y), bool)
    used[band[0]:band[1]] = True
    used[:6] = True  # DC
    harm = {}
    for h in range(2, 16):
        if f * h > 22000: break
        p, b = tone_power(Y, freqs, f * h)
        harm[h] = p
        used[b[0]:b[1]] = True
    audible = freqs < 22000
    rest = float(np.sum(Y[audible & ~used]))
    hp = sum(harm.values())
    even = sum(p for h, p in harm.items() if h % 2 == 0)
    db = lambda p: 10 * np.log10(max(p, 1e-30) / pf)
    return {
        "gain": 10 * np.log10(pf / pin),
        "thd": 100 * np.sqrt(hp / pf),
        "even": 100 * even / hp if hp > 0 else 0.0,
        "h": {h: db(harm.get(h, 0.0)) for h in (2, 3, 4, 5)},
        "inharm": db(rest),
    }


def jump(x, y):
    t0 = len(FREQS) * len(LEVELS) * STEP
    blk = int(0.002 * SR)
    out = []
    for j in (1, 2):
        start = int((t0 + j) * SR)
        row = []
        for ms in (5, 20, 100, 500):
            a = start + int(ms * SR / 1000)
            xi, yo = x[a:a + blk * 5], y[a:a + blk * 5]
            row.append(20 * np.log10(np.sqrt(np.mean(yo ** 2)) / np.sqrt(np.mean(xi ** 2))))
        out.append(row)
    return out


def steps(x, y):
    res = {}
    for i, f in enumerate(FREQS):
        for j, lv in enumerate(LEVELS):
            a = int(((i * len(LEVELS) + j) * STEP + 0.15) * SR)
            res[(f, lv)] = analyse_step(x[a:], y[a:], f)
    return res


def summary(paths):
    print("file                              g1k  r100  r5k  thd-18 thd-6  thd0 even  drop inh5k  env")
    for path in paths:
        _, data = wavfile.read(path)
        x, y = data[:, 0].astype(float), data[:, 1].astype(float)
        r = steps(x, y)
        g = r[(1000.0, -36)]["gain"]
        up, _ = jump(x, y)
        print(f"{path[-32:]:32s} {g:5.1f} {r[(100.0, -36)]['gain'] - g:5.1f} {r[(5000.0, -36)]['gain'] - g:5.1f} "
              f"{r[(1000.0, -18)]['thd']:6.2f} {r[(1000.0, -6)]['thd']:5.1f} {r[(1000.0, 0)]['thd']:5.1f} "
              f"{r[(1000.0, -18)]['even']:4.0f} {g - r[(1000.0, 0)]['gain']:5.1f} {r[(5000.0, 0)]['inharm']:5.0f} "
              f"{up[3] - up[0]:5.2f}")


def main(paths):
    if paths and paths[0] == "--summary":
        summary(paths[1:])
        return
    for path in paths:
        sr, data = wavfile.read(path)
        assert sr == SR
        x, left, right = data[:, 0].astype(float), data[:, 1].astype(float), data[:, 2].astype(float)
        corr = np.corrcoef(left, right)[0, 1]
        print(f"\n{path}   (L/R correlation {corr:.3f})")
        print("   Hz   dBFS    gain    thd%  even%     h2     h3     h4     h5  inharm")
        for i, f in enumerate(FREQS):
            for j, lv in enumerate(LEVELS):
                a = int(((i * len(LEVELS) + j) * STEP + 0.15) * SR)
                r = analyse_step(x[a:], left[a:], f)
                h = r["h"]
                print(f"{f:6.0f} {lv:5d} {r['gain']:7.2f} {r['thd']:7.2f} {r['even']:6.0f} "
                      f"{h[2]:6.0f} {h[3]:6.0f} {h[4]:6.0f} {h[5]:6.0f} {r['inharm']:7.0f}")
        up, down = jump(x, left)
        print("  jump -24 -> -6 dBFS, gain at 5/20/100/500 ms: " + " ".join(f"{g:6.2f}" for g in up))
        print("  jump -6 -> -24 dBFS, gain at 5/20/100/500 ms: " + " ".join(f"{g:6.2f}" for g in down))


if __name__ == "__main__":
    main(sys.argv[1:])
