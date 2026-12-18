#pragma once

// Chorus DSP: one self-contained EffectModule instance with three algorithms.
//
//   Classic    3 voices, sine LFOs at slightly different rates, gentle built-in
//              high-frequency roll-off, optional analog colour, full feedback.
//   Ensemble   in the spirit of a classic 70s ensemble pedal: one bucket-brigade voice (around
//              3 ms) swept by a triangle-like LFO, the dark band limit of a BBD, and the
//              pedal's own output on each side: the direct sound plus the voice, the voice
//              the louder of the two. With Spread up the right side's LFO runs a quarter
//              cycle from the left one, like two pedals side by side.
//   Dimension  in the spirit of a classic 80s rack stereo chorus: two bucket-brigade voices
//              swept in exact anti-phase by one triangle-like LFO, each band-limited
//              like a BBD, a mid/side output matrix whose side signal is high-passed
//              (bass stays centred) and little feedback. In mono the two voices' pitch
//              movement largely cancels, so it widens without audible detune. The
//              unit's four buttons (any combination) are parameters dim1..dim4: with
//              one in, the settings measured on a modelled unit replace Rate, Depth,
//              Delay, Feedback and Spread (dimensionButtonSetting below).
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
#include "../../Shared/Audio/EffectFrame.h"
#include <array>
#include <atomic>
#include <memory>

namespace lrc::chorus
{
    inline constexpr int maxVoices = 6;

    // What a combination of Dimension buttons sets. Measured with white noise on a
    // reference model of the unit (all 15 combinations; LrcMeasure and tools/measure.py).
    // The combinations reduce to eight sounds: the lowest button picks the delay range
    // (1, else 2, else 3/4), 1 or 2 together with 3 or 4 runs the LFO at 0.36 Hz, and 4
    // makes the cross-fed second voice almost as loud as the first.
    struct DimensionButtonSetting
    {
        float rateHz, centreMs, excursionMs;
        float crossfeed;   // k in L = a - k b, R = b - k a
        float wetTrim;     // wet gain, so that Mix 50% gives the unit's dry / wet balance
    };
    // nullptr for mask 0 (no button in)
    const DimensionButtonSetting* dimensionButtonSetting (int mask) noexcept;

    struct Targets;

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
        float bbdLowpassHz;        // band limit of a bucket-brigade line (0 = none)
        float bbdPoleHz;           // order 3: the extra one-pole's corner (0 = same as above)
        int   bbdOrder;            // 3 = one pole + a Q 1 section, 6 = Butterworth in three sections
        float bbdHighpassHz;       // one-pole low cut of the line (0 = none)
        float sideWidth;           // Dimension: cross-feed k of the inverted second voice at full Spread
        float unitDry;             // Ensemble: direct sound inside the unit's output (0 = none)
        float unitVoice;           // Ensemble: voice level beside unitDry
        float channelOffset;       // right LFO offset at full Spread, cycles (< 0 = the Phase control)
        float bbdQ = 1.0f;         // order 3: Q of the second-order section
        float unitDryLowCutHz = 0.0f;   // Ensemble: one-pole low cut of the direct sound (0 = none)
    };

    const AlgorithmConfig& getAlgorithmConfig (Algorithm a) noexcept;

    // Visualization data published by the audio thread once per block (the shared
    // part - mix, bypass, auto gain, band, peaks, block counter - comes from the frame).
    // Plain atomics: each value is independent, so a reader seeing a mix of two
    // blocks is harmless (it only draws). No locks, no allocation.
    struct VisualState : dsp::FrameVisualState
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
        std::atomic<float> spread { 0 };
        std::atomic<float> baseRateHz { 1 };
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
        const dsp::FrameVisualState* getFrameVisualState() const noexcept override { return &visual; }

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
        dsp::EffectFrame frame;      // band, mix, auto gain, output, bypass
        bool prepared = false;

        dsp::FrameParameters frameParameters() const noexcept;
        Targets makeTargets (float rateHz) const noexcept;
        void publishVisuals() noexcept;
    };
}
