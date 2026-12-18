#pragma once

// Saturator DSP (product name Brasa): one self-contained EffectModule instance with six
// saturation types that differ in their circuit, not only in settings.
//
//   Tape   Pre-emphasis into a soft symmetric curve and de-emphasis after it, so the
//          top saturates first and gets tamed; a small head bump, a gentle roll-off.
//   Tube   An asymmetric curve (even harmonics) whose gain sags after loud parts and
//          recovers over about 150 ms: the sound breathes.
//   Iron   A transformer: the lows are pushed into a soft curve harder than the highs
//          (they saturate first); a little bass lift and treble loss.
//   Clip   Straight, symmetric clipping with a small knee: holds the peaks back.
//   Phone  A 1960s desk phone: a narrow band with a carbon-mic resonance, an
//          asymmetric, gritty curve, and the line band-limiting it again.
//   Saw    Chainsaw fuzz: two hard clipping stages with lots of gain, then big boosts
//          in the lows and the upper mids around a scooped middle.
//
// Shared by all, per channel:
//   Low Cut -> type pre-EQ -> drive -> [4x oversampled: bias + curve] -> type post-EQ
//   -> dynamics -> level compensation -> Tone tilt -> High Cut
// Every curve's offset (the even harmonics, Tube and Bias) relaxes as the level rises,
// so heavy drive leaves no offset to thump when it stops.
// Dynamics (stereo-linked, from the curve's input level, which it sees before the curve's
// output: look-ahead): right lifts the attacks back out (the colour stays, the squashing
// goes), left turns the loud parts down further for a dense, even sound.
//
// The curve runs at 4x (linear-phase FIR half-bands), so the effect reports a latency
// of Oversampler4x::latency samples and delays its dry path by the same amount: dry
// and wet stay aligned at any Mix. Changing the type crossfades (30 ms) between two
// type engines. No JUCE dependency; real-time safe after prepare().

#include "SaturatorParameters.h"
#include "../../Shared/Audio/EffectModule.h"
#include "../../Shared/Audio/EffectFrame.h"
#include "../../Shared/Audio/Filters.h"
#include "../../Shared/Audio/Oversampler.h"
#include <array>
#include <memory>

namespace lrc::saturator
{
    // The static curve of a type: what the oversampled stage does to one sample, with
    // the given drive (0..1) and bias (0..1), before the type's filters and level
    // compensation. Pure function: the display draws it, the DSP runs it.
    float shapeSample (SatType, float x, float bias01) noexcept;
    // Gain into the curve for a Drive setting (linear), and the level compensation after it.
    float driveGain (SatType, float drive01) noexcept;
    float compensationGain (SatType, float drive01) noexcept;
    // The curve as the display shows it: input level (linear, full scale = 1) to output,
    // with drive, bias and level compensation (no filters, no dynamics).
    float transferCurve (SatType, float drive01, float bias01, float x) noexcept;

    // Visualization data published by the audio thread once per block (the shared part
    // - mix, bypass, auto gain, band, peaks, block counter - comes from the frame).
    struct VisualState : dsp::FrameVisualState
    {
        std::atomic<int>   type { 1 };
        std::atomic<float> drive { 0.35f };      // 0..1
        std::atomic<float> bias { 0 };           // 0..1
        std::atomic<float> tone { 0 };           // -1..1
        std::atomic<float> dynamics { 0 };       // -1..1
        std::atomic<float> inputLevel { 0 };     // peak of the wet input in the last block (linear)
        std::atomic<float> dynamicsGainDb { 0 }; // current gain of the dynamics stage
        std::atomic<float> sag { 0 };            // Tube: 0..1 how far the bias/gain has sagged
        std::atomic<double> sampleRate { 48000.0 };
    };

    class SaturatorProcessor final : public dsp::EffectModule
    {
    public:
        SaturatorProcessor();
        ~SaturatorProcessor() override;

        static const dsp::EffectDescriptor descriptor;
        const dsp::EffectDescriptor& getDescriptor() const noexcept override { return descriptor; }

        void prepare (const dsp::ProcessSpec& spec) override;
        void reset() noexcept override;
        void process (float* const* channels, int numChannels, int numSamples,
                      const dsp::TransportInfo& transport) noexcept override;

        void setBypassed (bool b) noexcept override { parameters.set (pBypass, b ? 1.0f : 0.0f); }
        bool isBypassed() const noexcept override   { return parameters.get (pBypass) >= 0.5f; }

        int getLatencySamples() const noexcept override { return dsp::Oversampler4x::latency; }
        double getTailSeconds() const noexcept override { return 0.0; }
        params::ParameterState& getParameters() noexcept override { return parameters; }

        const VisualState& getVisualState() const noexcept { return visual; }
        const dsp::FrameVisualState* getFrameVisualState() const noexcept override { return &visual; }

    private:
        struct Engine;
        struct Targets
        {
            float drive01, tone, dynamics, lowCutHz, highCutHz, bias01;
        };

        params::ParameterState parameters;
        std::array<std::unique_ptr<Engine>, numTypes> engines;
        VisualState visual;

        double sampleRate = 48000.0;
        int activeEngine = 1, fadingEngine = -1;
        dsp::Ramp typeFade;          // 0 -> 1 = fadingEngine -> activeEngine
        dsp::EffectFrame frame;      // band, mix, auto gain, output, bypass

        // The dry side waits for the oversampled wet side
        static constexpr int delaySize = 32;
        static_assert (delaySize > dsp::Oversampler4x::latency, "dry delay too short");
        std::array<dsp::EffectFrame::Sample, delaySize> dryDelay {};
        int dryPos = 0;
        int controlPhase = 0;
        bool prepared = false;

        Targets readTargets() const noexcept;
        dsp::FrameParameters frameParameters() const noexcept;
        void publishVisuals (float inputPeak) noexcept;
    };
}
