#pragma once

// Delay DSP: one self-contained EffectModule instance with three algorithms that
// differ in their processing, not only in settings.
//
//   Tape     The read head glides to a new time like a tape machine changing speed
//            (rate-limited glide, so the pitch bends instead of clicking), wow and
//            flutter (sine + random drift), tape saturation on the record side and a
//            band-limited loop (head bump high-pass, 6.5 kHz roll-off).
//   Digital  Clean and exact: whole-sample read heads; a new time is reached by an
//            equal-power crossfade between two heads (no pitch glide). With Tone at 0,
//            the cuts open and Drive at 0, the repeats are bit-exact copies.
//   Diffuse  Digital heads, but every pass through the loop goes through four
//            modulated allpass diffusers per channel (different for L and R), so each
//            repeat smears further into a room-like wash.
//
// Shared by all: Tone (tilt filter in the loop), Low/High Cut in the loop, Drive,
// Width (mono -> stereo -> ping-pong via the feedback matrix), Offset L/R, Ducking,
// Freeze. Loop safety: every filter in the loop has a gain <= 1, the loop gain is at
// most 0.98 (Freeze: exactly 1 with filters and saturation faded out), and a soft
// limiter above 0 dBFS bounds the loop whatever comes in.
//
// Each algorithm has its own delay lines; the inactive ones are kept filled with the
// input, so switching algorithm crossfades (60 ms) between primed engines; the loops
// fade in and out with it, so no delay line ever gets a seam.
// No JUCE dependency; real-time safe after prepare().

#include "DelayParameters.h"
#include "../../Shared/Audio/EffectModule.h"
#include "../../Shared/Audio/EffectFrame.h"
#include "../../Shared/Audio/DelayLine.h"
#include "../../Shared/Audio/Filters.h"
#include "../../Shared/Audio/Modulation.h"
#include <array>
#include <memory>

namespace lrc::delay
{
    // Static description of an algorithm (data, not code paths).
    struct AlgorithmConfig
    {
        const char* name;
        bool  tapeHead;            // gliding read head (pitch bends) instead of crossfading heads
        float loopLowpassHz;       // built-in roll-off in the loop (0 = none)
        float loopHighpassHz;      // built-in low cut in the loop (0 = none)
        float baseSaturation;      // saturation even at Drive 0 (0..1)
        float wowDeviation;        // peak relative pitch deviation of the slow modulation at Mod 100%
        float flutterDeviation;    // ... of the fast modulation (Tape)
        float wowHz, flutterHz;
        bool  diffuser;            // allpass diffusion in the loop
        float stereoRotation;      // rotation of the feedback signal between L/R (radians)
    };

    const AlgorithmConfig& getAlgorithmConfig (Algorithm a) noexcept;

    // Magnitude (dB, <= 0) of one pass through the loop filters at `hz`: Tone, Low Cut,
    // High Cut and the algorithm's built-in roll-offs, as the DSP runs them (analog
    // filters, bilinear with pre-warped cutoffs at `sampleRate`). The filter display draws
    // this; tests check it against the processor.
    float loopFilterResponseDb (Algorithm, float lowCutHz, float highCutHz, float tone, float hz,
                                double sampleRate = 48000.0) noexcept;

    // Visualization data published by the audio thread once per block (the shared part
    // - mix, bypass, auto gain, band, peaks, block counter - comes from the frame).
    struct VisualState : dsp::FrameVisualState
    {
        std::atomic<int>   algorithm { 0 };
        std::atomic<float> timeMsL { 375 }, timeMsR { 375 };   // current read times (glide / heads)
        std::atomic<float> loopGain { 0 };      // feedback gain per pass (1 = frozen)
        std::atomic<float> toneTilt { 0 };      // -1 dark .. 1 bright (with the loop cuts)
        std::atomic<float> stereo { 1 };        // 0 mono .. 1 stereo
        std::atomic<float> pingPong { 0 };      // 0 .. 1
        std::atomic<float> freeze { 0 };        // 0 .. 1
        std::atomic<float> blur { 0 };          // diffusion per pass (Diffuse)
        std::atomic<float> modulation { 0 };    // 0 .. 1
        std::atomic<float> duckGain { 1 };      // current wet gain from ducking
        std::atomic<float> inputLevel { 0 };    // peak of the dry input in the last block
        std::atomic<bool>  synced { false };
        std::atomic<float> lofi { 0 };          // 0 .. 1 (1.1)
        std::atomic<float> shiftSemitones { 0 };
        std::atomic<int>   msMode { 0 };        // 0 stereo, 1 mid, 2 side
        std::atomic<double> sampleRate { 48000.0 };
    };

    class DelayProcessor final : public dsp::EffectModule
    {
    public:
        DelayProcessor();
        ~DelayProcessor() override;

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

        // Seeds the wow/drift generators (deterministic per instance; tests use it).
        void setModulationSeed (std::uint64_t seed) noexcept { modSeed = seed; }

        static constexpr float maxLoopGain = 0.98f;
        // Tail = time for the repeats to fall by 80 dB at the current loop gain; Freeze
        // reports an infinite tail (VST3 kInfiniteTail).
        static constexpr double maxTailSeconds = 1200.0;

    private:
        struct Engine;
        params::ParameterState parameters;
        std::array<std::unique_ptr<Engine>, numAlgorithms> engines;
        VisualState visual;

        double sampleRate = 48000.0;
        std::uint64_t modSeed = 0x4C524344656C6179ull;   // "LRCDelay"
        int activeEngine = 0, fadingEngine = -1;
        dsp::Ramp algorithmFade;     // 0 -> 1 = fadingEngine -> activeEngine
        dsp::EffectFrame frame;      // band, mix, auto gain, output, bypass
        float duckEnv = 0.0f, duckGainNow = 1.0f, duckGainTarget = 1.0f, duckAttack = 0.0f, duckRelease = 0.0f;
        float duckAmount = 0.0f, duckSmoothCoeff = 0.0f;
        int controlPhase = 0;        // control blocks run on a fixed grid, whatever the host block size
        float duckStep = 0.0f;       // Duck knob, smoothed per control block
        dsp::Smoother msMid, msSide; // M/S input weights (Stereo = 0 / 0)
        float lastTimeMs = 375.0f;
        double lastBpm = 0.0;        // so a reset() after playback keeps the synced time
        bool prepared = false;

        struct Targets;
        Targets readTargets (const dsp::TransportInfo&) const noexcept;
        dsp::FrameParameters frameParameters() const noexcept;
        void publishVisuals (float inputPeak, bool synced) noexcept;
    };
}
