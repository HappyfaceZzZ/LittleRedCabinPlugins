#pragma once

// The Delay display: the echoes themselves, drawn from the real DSP state
// (VisualState atomics published by the audio thread once per block).
//
//   x axis   time after a sound (0 at the left, where the dry "IN" marker sits)
//   lanes    left channel above the centre line, right channel below it
//   bars     one per repeat, at its real time (Time, sync, Offset L/R, the tape head
//            gliding) with its real level (Feedback, Width / ping-pong routing,
//            loop losses), on a dB scale so the decay stays readable
//   blur     Diffuse: every repeat is drawn wider than the one before
//   wobble   Tape / Digital with Mod: the repeats sway a little in time
//   light    each repeat lights up when the input that made it comes round again
//            (input level history, dimmed by ducking); Freeze holds them all lit
// When no audio is being processed the light stops moving.

#include "DelayProcessor.h"
#include "../../Shared/UI/VisualizationPanel.h"

namespace lrc::delay
{
    class DelayVisualizer : public ui::VisualizationPanel
    {
    public:
        DelayVisualizer (const VisualState& state, bool compactStyle);

        struct Echo { float seconds = 0, level = 0; int lane = 0, pass = 1; };
        static constexpr int maxEchoes = 48;
        // Current echo pattern (for tests)
        int getNumEchoes() const noexcept { return numEchoes; }
        // Left legend text ("ECHOES"); the expanded editor draws its tabs there instead.
        void setLegendTitle (const juce::String& s) { legendTitle = s; repaint(); }
        const Echo& getEcho (int i) const noexcept { return echoes[(size_t) i]; }

    protected:
        void update (double seconds) override;
        void paintContent (juce::Graphics& g, juce::Rectangle<float> area) override;

    private:
        void computeEchoes();
        float inputLevelAgo (double seconds) const noexcept;

        const VisualState& state;
        bool compact;
        juce::String legendTitle { "ECHOES" };

        // Published values
        int algorithm = 0;
        float timeL = 375, timeR = 375, loopGain = 0.35f, tone = 0, stereo = 1, pingPong = 0, freeze = 0,
              blur = 0, modulation = 0, duckGain = 1, mix = 0.3f;
        bool bypassed = false, running = false, synced = false;
        std::uint32_t lastCounter = 0;
        double sinceUpdate = 10.0, clock = 0.0;

        std::array<Echo, maxEchoes> echoes {};
        int numEchoes = 0;
        float windowSeconds = 2.0f;

        // Input level history (one entry per frame, newest at `historyHead`)
        static constexpr int historySize = 720;
        std::array<float, historySize> historyLevel {};
        std::array<double, historySize> historyTime {};
        int historyHead = 0;
        float recentPeak = 0.05f;
    };
}
