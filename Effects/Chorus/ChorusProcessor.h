#pragma once

// Chorus DSP: one self-contained EffectModule instance with three algorithms.
//
//   Classic    3 voices, sine LFOs at slightly different rates, gentle built-in
//              high-frequency roll-off, optional analog colour, full feedback.
//   Ensemble   6 voices with decorrelated rates/phases/positions, a slow chorus LFO
//              plus a faint fast vibrato per voice (string-ensemble style), stronger
//              drift, sqrt(N)-normalised summing, reduced feedback.
//   Dimension  a complementary voice pair with rounded-triangle LFOs in anti-phase,
//              a mid/side output matrix whose side signal is high-passed (bass stays
//              centred) and little feedback. In mono the two voices' pitch movement
//              largely cancels, so it widens without audible detune.
//
// Each algorithm has its own delay lines; all of them are kept filled with the input,
// so switching algorithm crossfades (40 ms) between two fully primed engines.
// No JUCE dependency; real-time safe after prepare().

#include "ChorusParameters.h"
#include "../../Shared/Audio/EffectModule.h"
#include "../../Shared/Audio/DelayLine.h"
#include "../../Shared/Audio/Filters.h"
#include "../../Shared/Audio/Modulation.h"
#include "../../Shared/Audio/ParameterSmoothing.h"
#include "../../Shared/Audio/FocusBand.h"
#include "../../Shared/Audio/AutoGain.h"
#include <array>
#include <atomic>
#include <memory>

namespace lrc::chorus
{
    inline constexpr int maxVoices = 6;

    // Static description of an algorithm (data, not code paths).
    struct VoiceConfig
    {
        float delayFactor;   // multiplies the centre delay
        float rateFactor;    // multiplies the base rate
        float phase;         // initial LFO phase (cycles)
        float pan;           // -1..1 at full spread
    };

    struct AlgorithmConfig
    {
        const char* name;
        int numVoices;
        VoiceConfig voices[maxVoices];
        dsp::LfoShape shape;
        float maxExcursionMs;      // excursion at 100% depth (slow rates)
        float maxPitchDeviation;   // peak relative pitch deviation at 100% depth (0.03 = 3%)
        float feedbackScale;       // scales the Feedback control
        float driftScale;          // scales the Drift control (0 = no drift)
        float builtInLowpassHz;    // gentle one-pole roll-off of the wet signal
        float vibratoAmountMs;     // fast vibrato excursion at 100% depth (0 = none)
        bool  complementaryPair;   // Dimension: anti-phase pair + M/S matrix
        float sideHighpassHz;      // Dimension: side signal high-pass
    };

    const AlgorithmConfig& getAlgorithmConfig (Algorithm a) noexcept;

    // Visualization data published by the audio thread once per block.
    // Plain atomics: each value is independent, so a reader seeing a mix of two
    // blocks is harmless (it only draws). No locks, no allocation.
    struct VisualState
    {
        struct Voice
        {
            std::atomic<float> phase { 0 };        // LFO phase (cycles, left channel)
            std::atomic<float> rateHz { 0 };       // current rate including drift
            std::atomic<float> centreMs { 0 };     // centre delay including drift
            std::atomic<float> pan { 0 };          // -1..1 (after spread)
        };
        std::atomic<int>   algorithm { 0 };
        std::atomic<int>   numVoices { 0 };
        std::atomic<float> excursionMs { 0 };      // current modulation excursion
        std::atomic<float> maxExcursionMs { 1 };   // excursion at 100% depth for this algorithm/rate
        std::atomic<float> channelOffset { 0 };    // right channel LFO offset (cycles)
        std::atomic<float> delayMs { 14 };
        std::atomic<float> feedback { 0 };
        std::atomic<float> mix { 0 };
        std::atomic<float> spread { 0 };
        std::atomic<float> baseRateHz { 1 };
        std::atomic<bool>  bypassed { false };
        std::atomic<float> autoGainDb { 0 };      // current auto gain correction
        std::atomic<bool>  bandOn { false };
        std::atomic<float> bandLowHz { 200 }, bandHighHz { 5000 };   // effective (ordered) edges
        std::atomic<float> inPeak[2]  { 0, 0 };    // max since the UI last read it
        std::atomic<float> outPeak[2] { 0, 0 };
        std::atomic<std::uint32_t> blockCounter { 0 };
        Voice voices[maxVoices];
    };

    class ChorusProcessor final : public dsp::EffectModule
    {
    public:
        ChorusProcessor();
        ~ChorusProcessor() override;

        static const dsp::EffectDescriptor descriptor;
        const dsp::EffectDescriptor& getDescriptor() const noexcept override { return descriptor; }

        void prepare (const dsp::ProcessSpec& spec) override;
        void reset() noexcept override;
        void process (float* const* channels, int numChannels, int numSamples,
                      const dsp::TransportInfo& transport) noexcept override;

        void setBypassed (bool b) noexcept override { parameters.set (pBypass, b ? 1.0f : 0.0f); }
        bool isBypassed() const noexcept override   { return parameters.get (pBypass) >= 0.5f; }

        double getTailSeconds() const noexcept override;
        params::ParameterState& getParameters() noexcept override { return parameters; }

        const VisualState& getVisualState() const noexcept { return visual; }

        // Seeds the drift generators (deterministic per instance; tests use it).
        void setDriftSeed (std::uint64_t seed) noexcept { driftSeed = seed; }

        // Effective modulation rate for the given settings (tempo sync aware).
        static float effectiveRate (float rateHz, bool sync, int division, double bpm) noexcept;

    private:
        struct Engine;
        params::ParameterState parameters;
        std::array<std::unique_ptr<Engine>, numAlgorithms> engines;
        VisualState visual;

        double sampleRate = 48000.0;
        int maxBlock = 512;
        std::uint64_t driftSeed = 0x4C52434368727573ull;   // "LRCChrus"

        int activeEngine = 0, fadingEngine = -1;
        dsp::Ramp algorithmFade;     // 0 -> 1 = fadingEngine -> activeEngine
        dsp::Ramp bypassFade;        // 1 = fully bypassed
        dsp::Smoother mixSmoother, outputSmoother;
        dsp::FocusBand focusBand;
        dsp::AutoGain autoGain;
        dsp::Ramp bandFade, soloFade;                   // 1 = band processing / solo fully on
        dsp::Smoother bandLowLog, bandHighLog;          // edges in log(Hz), smoothed per control block
        bool prepared = false;

        void publishVisuals (const float* peaksIn, const float* peaksOut) noexcept;
    };
}
