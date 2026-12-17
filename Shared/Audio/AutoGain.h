#pragma once

// Auto gain: compares the loudness of an effect's input and output and applies a
// slow, smooth correction so the output stays as loud as the input.
//
// - Loudness: K-weighting (ITU-R BS.1770 pre-filter + RLB high-pass), summed over the
//   channels, integrated with a ~1.5 s time constant on both sides, so the gain
//   follows the effect's settings, not the music's dynamics (no pumping).
// - The correction is limited to +-12 dB and frozen while the input is near silence,
//   so it never chases noise floors or fades.
// - When the effect output is identical to its input (e.g. Mix 0 %), both sides are
//   resynchronised and the gain returns to exactly 1: the effect stays bit-exact.
// - Disabled: the gain glides back to exactly 1.
// - Optional input gate (effects with long tails, e.g. Delay): measurement pauses and
//   the correction holds as soon as the input falls well below its recent level, so
//   the tail that rings on after the input stops is never measured, never pumps and
//   is never lifted. An optional boost limit keeps a held correction modest.
//
// Usage per sample:   g = autoGain.next();  out *= g;
// and per control block (after the samples were measured with measure()):
//   autoGain.update (identityBlock && inputWasAudible);

#include "AudioUtilities.h"
#include "ParameterSmoothing.h"
#include <array>
#include <cmath>

namespace lrc::dsp
{
    class AutoGain
    {
    public:
        static constexpr float maxCorrectionDb = 12.0f;

        void prepare (double sr) noexcept
        {
            sampleRate = sr > 0 ? sr : 48000.0;
            designKWeighting();
            energyCoeff = 1.0 - std::exp (-1.0 / (1.5 * sampleRate));
            fastCoeff = 1.0 - std::exp (-1.0 / (0.05 * sampleRate));
            referenceCoeff = 1.0 - std::exp (-1.0 / (3.0 * sampleRate));
            gain.prepare (sampleRate, 400.0f);
            reset();
        }

        void reset() noexcept
        {
            for (auto& f : filters) f = {};
            energyIn = energyOut = 0.0;
            inputFast = inputReference = 0.0;
            gateOpen = true;
            gain.reset (1.0f);
            correctionDb = 0.0f;
        }

        void setEnabled (bool e) noexcept { enabled = e; }
        bool isEnabled() const noexcept { return enabled; }
        // Hold the current correction (e.g. while soloing a band).
        void setFrozen (bool f) noexcept { frozen = f; }

        // Input gate for effects whose output rings on after the input stops (see above).
        // Off by default.
        void setInputGate (bool shouldGate) noexcept { gated = shouldGate; if (! gated) gateOpen = true; }
        bool isMeasuring() const noexcept { return gateOpen; }
        // Largest boost (dB, <= maxCorrectionDb). Cuts can always reach -maxCorrectionDb.
        void setMaxBoostDb (float db) noexcept { maxBoostDb = std::clamp (db, 0.0f, maxCorrectionDb); }

        // Feed one stereo sample of the effect's input and its output (before this gain).
        void measure (float inL, float inR, float outL, float outR) noexcept
        {
            // Bounded detection: a broken sample can not swing the gain for seconds.
            auto limit = [] (float v) { return std::clamp (v, -4.0f, 4.0f); };
            const double ei = square (filters[0].process (limit (inL)))  + square (filters[1].process (limit (inR)));
            const double eo = square (filters[2].process (limit (outL))) + square (filters[3].process (limit (outR)));
            if (gated)
            {
                // Fast (50 ms) and reference (3 s) input energies. The gate is open while
                // the input is audible and not far below its own recent level.
                inputFast      += fastCoeff * (ei - inputFast);
                inputReference += referenceCoeff * (ei - inputReference);
                gateOpen = inputFast > silenceEnergy && inputFast > inputReference * gateRatio;
                if (! gateOpen) return;
            }
            energyIn  += energyCoeff * (ei - energyIn);
            energyOut += energyCoeff * (eo - energyOut);
        }

        // Once per control block. identityBlock: the output equalled the input exactly
        // and the input was not silent (in silence both are zero, which proves nothing).
        void update (bool identityBlock) noexcept
        {
            if (identityBlock)
            {
                energyOut = energyIn;
                for (int c = 0; c < 2; ++c) filters[(size_t) c + 2] = filters[(size_t) c];
            }

            float targetDb = correctionDb;
            if (! enabled)
                targetDb = 0.0f;
            else if (! frozen && gateOpen && energyIn > silenceEnergy && energyOut > silenceEnergy * 1.0e-3)
                targetDb = (float) (10.0 * std::log10 (energyIn / energyOut));

            targetDb = std::clamp (targetDb, -maxCorrectionDb, maxBoostDb);
            if (std::abs (targetDb) < 0.02f) targetDb = 0.0f;   // inaudible: keep exact unity
            correctionDb = targetDb;
            gain.setTarget (targetDb == 0.0f ? 1.0f : dbToGain (targetDb));
        }

        float next() noexcept { return gain.next(); }
        float getCurrentGain() const noexcept { return gain.getCurrent(); }
        float getCorrectionDb() const noexcept { return correctionDb; }

    private:
        struct Biquad
        {
            float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
            float s1 = 0, s2 = 0;
            float process (float x) noexcept
            {
                const float y = b0 * x + s1;
                s1 = flushDenormal (b1 * x - a1 * y + s2);
                s2 = flushDenormal (b2 * x - a2 * y);
                return y;
            }
        };
        struct KFilter
        {
            Biquad shelf, highpass;
            float process (float x) noexcept { return highpass.process (shelf.process (x)); }
        };

        static double square (float v) noexcept { return (double) v * (double) v; }

        void designKWeighting() noexcept
        {
            // BS.1770 filters re-derived for any sample rate (as in libebur128).
            Biquad shelf, hp;
            {
                const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
                const double K = std::tan (3.14159265358979 * f0 / sampleRate);
                const double Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
                const double a0 = 1.0 + K / Q + K * K;
                shelf.b0 = (float) ((Vh + Vb * K / Q + K * K) / a0);
                shelf.b1 = (float) (2.0 * (K * K - Vh) / a0);
                shelf.b2 = (float) ((Vh - Vb * K / Q + K * K) / a0);
                shelf.a1 = (float) (2.0 * (K * K - 1.0) / a0);
                shelf.a2 = (float) ((1.0 - K / Q + K * K) / a0);
            }
            {
                const double f0 = 38.13547087602444, Q = 0.5003270373238773;
                const double K = std::tan (3.14159265358979 * f0 / sampleRate);
                const double a0 = 1.0 + K / Q + K * K;
                hp.b0 = 1.0f; hp.b1 = -2.0f; hp.b2 = 1.0f;
                hp.a1 = (float) (2.0 * (K * K - 1.0) / a0);
                hp.a2 = (float) ((1.0 - K / Q + K * K) / a0);
            }
            for (auto& f : filters) { f.shelf = shelf; f.highpass = hp; }
        }

        static constexpr double silenceEnergy = 1.0e-7;   // about -70 dB
        static constexpr double gateRatio = 0.1;          // gate closes 10 dB below the reference

        double sampleRate = 48000.0, energyCoeff = 0.0, energyIn = 0.0, energyOut = 0.0;
        double fastCoeff = 0.0, referenceCoeff = 0.0, inputFast = 0.0, inputReference = 0.0;
        bool gated = false, gateOpen = true;
        float maxBoostDb = maxCorrectionDb;
        std::array<KFilter, 4> filters;   // in L, in R, out L, out R
        Smoother gain;
        float correctionDb = 0.0f;
        bool enabled = true, frozen = false;
    };
}
