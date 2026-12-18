#pragma once

// Reverb DSP (product name Norrsken): one self-contained EffectModule instance with six
// modes built on one reverb core. The modes differ in what happens around the core and
// inside its loop, not only in settings.
//
//   Shimmer  Octave-up pitch shifters (a fifth above that at high Aurora) inside the loop:
//            every pass climbs, filtered so the climb fades out in the air.
//   Bloom    The input enters the core through a train of taps that grows louder over
//            the bloom time (Aurora): the reverb opens slowly after each note.
//   Cloud    A short fade-in (0.1 - 0.4 s), deep diffusion, an allpass inside every core
//            line and deep, slow modulation in a large core: no attack, no echoes, a haze.
//   Chorale  Three formant filters on the tail, gliding between the vowels oo, oh and ah:
//            a faint choir in the room.
//   Swell    An onset detector restarts a fade-in on every new note: notes and their
//            tail swell in without the attack (the direct sound is part of the wet).
//   Echo     A three-head tape echo (wow, saturation, a darker loop) whose repeats run
//            into the core and dissolve.
//
// The core, per engine: Low Cut -> pre-delay -> [mode pre-stage] -> allpass diffusion ->
// 8-line feedback delay network (Householder matrix). Every line is modulated slowly
// and irregularly (a sine and a random drift each), and damped in two bands: Air
// sets how long the top rings against the low end. A loop governor keeps the energy
// bounded whatever happens (Shimmer climbing, Freeze); Freeze holds the loop at a
// gain of exactly 1 (the damping fades out, the input fades out), and the governor
// holds the frozen level while the shimmer and the modulation keep it moving.
// Ducking turns the wet down while the input is loud (applied after auto gain).
//
// Changing the mode starts a fresh engine for the new mode while the old one stops
// taking input and rings out under a 1.5 s fade. No JUCE dependency; real-time safe
// after prepare().

#include "ReverbParameters.h"
#include "../../Shared/Audio/EffectModule.h"
#include "../../Shared/Audio/EffectFrame.h"
#include "../../Shared/Audio/DelayLine.h"
#include "../../Shared/Audio/Filters.h"
#include "../../Shared/Audio/Modulation.h"
#include <array>
#include <memory>

namespace lrc::reverb
{
    // How long the low and the top end ring, relative to Decay, for an Air setting (-1..1).
    struct DecayBands { float lowMultiplier, highMultiplier; };
    DecayBands decayBands (float air) noexcept;
    // Crossover between the two damped bands (Hz)
    inline constexpr float dampingCrossoverHz = 2500.0f;

    // Visualization data published by the audio thread once per block (the shared part
    // - mix, bypass, auto gain, band, peaks, block counter - comes from the frame).
    struct VisualState : dsp::FrameVisualState
    {
        std::atomic<int>   mode { 0 };
        std::atomic<float> decaySeconds { 4.5f };
        std::atomic<float> size { 0.6f };       // 0..1
        std::atomic<float> glow { 0.5f };       // 0..1
        std::atomic<float> air { 0.2f };        // -1..1
        std::atomic<float> preDelayMs { 20 };
        std::atomic<float> freeze { 0 };        // 0..1
        std::atomic<float> tailLevel { 0 };     // peak of the wet output in the last block (linear)
        std::atomic<float> inputLevel { 0 };    // peak of the wet input in the last block (linear)
        std::atomic<float> duckGain { 1 };
        std::atomic<float> swellGain { 1 };     // Swell: the current fade-in (0..1)
        std::atomic<float> vowel { 0 };         // Chorale: 0 = oo, 1 = oh, 2 = ah
        std::atomic<double> sampleRate { 48000.0 };
    };

    class ReverbProcessor final : public dsp::EffectModule
    {
    public:
        ReverbProcessor();
        ~ReverbProcessor() override;

        static const dsp::EffectDescriptor descriptor;
        const dsp::EffectDescriptor& getDescriptor() const noexcept override { return descriptor; }

        void prepare (const dsp::ProcessSpec& spec) override;
        void reset() noexcept override;
        void process (float* const* channels, int numChannels, int numSamples,
                      const dsp::TransportInfo& transport) noexcept override;

        void setBypassed (bool b) noexcept override { parameters.set (pBypass, b ? 1.0f : 0.0f); }
        bool isBypassed() const noexcept override   { return parameters.get (pBypass) >= 0.5f; }

        // Decay x 1.5 (the -90 dB point) plus pre-delay, bloom and echoes; Freeze rings forever.
        double getTailSeconds() const noexcept override;
        params::ParameterState& getParameters() noexcept override { return parameters; }

        const VisualState& getVisualState() const noexcept { return visual; }
        const dsp::FrameVisualState* getFrameVisualState() const noexcept override { return &visual; }

        // Seeds the modulation (deterministic per instance; tests use it).
        void setModulationSeed (std::uint64_t seed) noexcept { modSeed = seed; }

        static constexpr double maxTailSeconds = 120.0;
        static constexpr float modeFadeSeconds = 1.5f;

    private:
        struct Engine;
        struct Targets
        {
            float decaySeconds, size01, glow01, air, preDelayMs, lowCutHz, freeze;
        };

        params::ParameterState parameters;
        std::array<std::unique_ptr<Engine>, 2> engines;   // the active one and the one ringing out
        VisualState visual;

        double sampleRate = 48000.0;
        std::uint64_t modSeed = 0x4E6F7272736B656Eull;   // "Norrsken"
        int active = 0;
        bool fading = false, hurried = false;
        dsp::Ramp modeFade;          // 1 -> 0 on the engine ringing out
        dsp::EffectFrame frame;      // band, mix, auto gain, output, bypass
        float duckEnv = 0.0f, duckGainNow = 1.0f, duckStep = 0.0f, duckAttack = 0.0f, duckRelease = 0.0f;
        int controlPhase = 0;
        bool prepared = false;

        Targets readTargets() const noexcept;
        dsp::FrameParameters frameParameters() const noexcept;
        void publishVisuals (float inputPeak, float tailPeak) noexcept;
    };
}
