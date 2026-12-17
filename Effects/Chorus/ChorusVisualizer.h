#pragma once

// The Chorus display: one flowing curve per modulation voice, drawn from the real
// DSP state (VisualState atomics published by the audio thread once per block).
//
//   x axis   time (2.4 s window; the dots sit at "now", the faded part ahead of
//            them is where the LFOs are heading)
//   y axis   delay time: each curve is centred at its voice's own centre delay, so
//            the Delay control moves the curves up/down and the voices fan apart
//   height   modulation excursion (Depth, capped by the pitch limit at fast rates)
//   speed    the voices' actual rates (Rate, tempo sync, drift)
//   thin     right-channel curves: their offset is the stereo phase (Spread)
//   weight   line weight follows Feedback, brightness follows Mix
// When no audio is being processed the curves stop, because the LFOs do.

#include "ChorusProcessor.h"
#include "../../Shared/UI/VisualizationPanel.h"

namespace lrc::chorus
{
    class ChorusVisualizer : public ui::VisualizationPanel
    {
    public:
        ChorusVisualizer (const VisualState& state, bool compactStyle);

    protected:
        void update (double seconds) override;
        void paintContent (juce::Graphics& g, juce::Rectangle<float> area) override;

    private:
        struct Voice { double phase = 0, published = 0, rate = 0; float centreMs = 14, pan = 0; };

        const VisualState& state;
        bool compact;
        Voice voices[maxVoices];
        int numVoices = 3, algorithm = 0;
        float excursionNorm = 0.3f, channelOffset = 0, feedback = 0, mix = 0.35f, delayMs = 14;
        bool bypassed = false, running = false;
        std::uint32_t lastCounter = 0;
        double sinceUpdate = 10.0;

        static constexpr double windowSeconds = 2.4;
    };
}
