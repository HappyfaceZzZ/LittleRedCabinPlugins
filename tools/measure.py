"""Analyse LrcMeasure recordings (input, left out, right out; white noise in).

For each output channel the input is cross-correlated with the output in short windows.
With white noise that gives the impulse response of the moment: a peak at lag 0 is the
direct sound, the strongest later peak the delayed (chorus) voice. From that:

  dry / wet    levels of the direct sound and of the delayed voice
  delay        min / mean / max of the voice's delay, its LFO rate and shape
               (shape: 0 = sine, 1 = triangle)
  wet spectrum power spectrum of everything but the direct sound (output power minus the
               flat dry part), in dB relative to 500 Hz: the delay path's tone

Usage: python tools/measure.py file.wav [file.wav ...]
"""
import sys
import numpy as np
from scipy.io import wavfile
from scipy.signal import welch

SR = 48000
WIN, HOP, MAXLAG = 2048, 512, 1600


def windows(x, y):
    n = 1
    while n < WIN + MAXLAG: n *= 2
    for start in range(0, len(x) - WIN - MAXLAG, HOP):
        xs = x[start:start + WIN]
        ys = y[start:start + WIN + MAXLAG]
        X = np.fft.rfft(xs, n)
        Y = np.fft.rfft(ys, n)
        h = np.fft.irfft(np.conj(X) * Y, n)[:MAXLAG] / np.dot(xs, xs)
        yield h


def analyse_channel(x, y):
    dry, wet, delay, polarity, mirror = [], [], [], [], []
    kern = np.hanning(33); kern /= kern.sum()
    for h in windows(x, y):
        dry.append(h[0])
        e = np.convolve(h ** 2, kern, mode="same")
        e[:24] = 0.0                                 # the direct sound and its filter
        k = int(np.argmax(e))
        lo, hi = max(24, k - 40), min(len(e), k + 40)
        w = e[lo:hi]
        delay.append(float(np.dot(np.arange(lo, hi), w) / max(1e-20, w.sum())) / SR * 1000.0)
        wet.append(float(np.sqrt(e[lo:hi].sum())))
        polarity.append(float(np.sign(h[int(round(np.dot(np.arange(lo, hi), w) / max(1e-20, w.sum())))])))
        mirror.append((k, e, h))
    dry, wet, delay = np.array(dry), np.array(wet), np.array(delay)
    # a second voice mirrored around the mean delay (Dimension-style anti-phase pair)?
    centre = int(round(np.median(delay) / 1000.0 * SR))
    ratios, signs = [], []
    for k, e, h in mirror:
        m = 2 * centre - k
        if abs(m - k) > 20 and 24 <= m < len(e):
            j = max(24, m - 6) + int(np.argmax(e[max(24, m - 6):m + 7]))
            ratios.append(e[j] / max(1e-20, e[k]))
            seg = h[max(0, j - 3):j + 4]
            signs.append(float(np.sign(seg[np.argmax(np.abs(seg))]) * np.sign(h[k])))
    out_track = delay
    out = {"track": out_track, "polarity": float(np.mean(polarity)),
           "mirror": float(10 * np.log10(np.median(ratios))) if ratios else float("nan"),
           "mirrorsign": float(np.mean(signs)) if signs else float("nan"),
           "dry": float(np.median(np.abs(dry))),
           "dmin": float(np.percentile(delay, 3)), "dmean": float(np.median(delay)), "dmax": float(np.percentile(delay, 97))}

    # LFO rate and shape from the delay track (one value per hop)
    t = delay - np.median(delay)
    t = np.clip(t, np.percentile(t, 1), np.percentile(t, 99))
    rate_sr = SR / HOP
    spec = np.abs(np.fft.rfft(t * np.hanning(len(t)), 16 * len(t)))
    freqs = np.fft.rfftfreq(16 * len(t), 1 / rate_sr)
    band = (freqs > 0.05) & (freqs < 10)
    f0 = float(freqs[band][np.argmax(spec[band])])
    out["rate"] = f0
    tt = np.arange(len(t)) / rate_sr
    errs = {}
    for name in ("sine", "tri"):
        err = 1e9
        for ph in np.linspace(0, 1, 90, endpoint=False):
            p = (f0 * tt + ph) % 1.0
            m = np.sin(2 * np.pi * p) if name == "sine" else 4 * np.abs(p - 0.5) - 1
            amp = np.dot(m, t) / np.dot(m, m)
            err = min(err, float(np.mean((t - amp * m) ** 2)))
        errs[name] = err
    out["fit"] = 1.0 - min(errs.values()) / max(1e-12, float(np.mean(t ** 2)))   # 1 = the track is a clean LFO
    out["shape"] = "triangle" if errs["tri"] < errs["sine"] else "sine"

    # Spectrum of what is not the direct sound: output power minus the (flat) dry part
    f, pxx = welch(x, SR, nperseg=8192)
    _, pyy = welch(y, SR, nperseg=8192)
    wetp = np.maximum(pyy / pxx - out["dry"] ** 2, 1e-12)
    ref = wetp[np.argmin(np.abs(f - 500))]
    out["wetdb"] = float(10 * np.log10(ref))
    out["resp"] = {fr: float(10 * np.log10(wetp[np.argmin(np.abs(f - fr))] / ref))
                   for fr in (100, 1000, 2000, 3000, 4000, 6000, 8000, 12000)}
    return out


def main():
    for path in sys.argv[1:]:
        sr, d = wavfile.read(path)
        x, l, r = d[:, 0].astype(np.float64), d[:, 1].astype(np.float64), d[:, 2].astype(np.float64)
        g = lambda y: 20 * np.log10(np.sqrt(np.mean(y ** 2)) / np.sqrt(np.mean(x ** 2)))
        corr = float(np.corrcoef(l, r)[0, 1])
        mono = 20 * np.log10(np.sqrt(np.mean((0.5 * (l + r)) ** 2)) / np.sqrt(0.5 * (np.mean(l ** 2) + np.mean(r ** 2))))
        print(f"\n{path}: level L {g(l):+.1f} dB  R {g(r):+.1f} dB  L/R corr {corr:.2f}  mono fold {mono:+.1f} dB")
        tracks = {}
        for name, y in (("L", l), ("R", r)):
            a = analyse_channel(x, y)
            tracks[name] = a["track"]
            resp = "  ".join(f"{k/1000:g}k {v:+.1f}" if k >= 1000 else f"{k} {v:+.1f}" for k, v in a.get("resp", {}).items())
            print(f"  {name}: dry {a['dry']:.2f}  wet(500 Hz) {a['wetdb']:+.1f} dB  delay {a['dmin']:.2f}/{a['dmean']:.2f}/{a['dmax']:.2f} ms"
                  f"  LFO {a['rate']:.2f} Hz {a['shape']} (fit {a['fit']:.2f})")
            print(f"     wet spectrum re 500 Hz: {resp}")
            print(f"     voice polarity {a['polarity']:+.2f}, mirrored second voice {a['mirror']:+.1f} dB (sign vs first {a['mirrorsign']:+.2f})")
        tl, tr = tracks["L"], tracks["R"]
        print(f"  delay tracks L vs R: correlation {np.corrcoef(tl, tr)[0, 1]:+.2f} (+1 same movement, -1 anti-phase)")


if __name__ == "__main__":
    main()
