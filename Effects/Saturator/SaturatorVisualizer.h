#pragma once

// The Saturator display: what the curve does, drawn from the real DSP state
// (VisualState atomics published by the audio thread once per block).
//
//   CURVE      the selected type's curve at the current Drive and Bias (the same
//              function the DSP runs, scaled to fill the box), over a faint line of what
//              clean would be. A dot rides the curve at the current input level.
//   HARMONICS  bars for the 2nd to 12th harmonic of a sine at that level, in dB below
//              the fundamental: odd ones in terracotta, even ones in mustard. The THD
//              reads out at the top right.
// When no audio runs, both show a -6 dBFS sine, so the display still tells what the
// settings do.

#include "SaturatorProcessor.h"
#include "../../Shared/UI/VisualizationPanel.h"

namespace lrc::saturator
{
    class SaturatorVisualizer : public ui::VisualizationPanel
    {
    public:
        explicit SaturatorVisualizer (const VisualState& state);

        static constexpr int numHarmonics = 12;
        // Current analysis (tests): harmonic k in dB relative to the fundamental (k = 2..12)
        float getHarmonicDb (int k) const noexcept { return harmonicDb[(size_t) k]; }
        float getThdPercent() const noexcept { return thdPercent; }
        float getLevel() const noexcept { return level; }

    protected:
        void update (double seconds) override;
        void paintContent (juce::Graphics& g, juce::Rectangle<float> area) override;

    private:
        void analyse();
        float curve (float x) const noexcept;

        const VisualState& state;
        int type = 1;
        float drive = 0.35f, bias = 0.0f, mix = 1.0f;
        float level = 0.5f, peakLevel = 0.0f, scale = 1.0f;
        bool running = false, bypassed = false;
        std::uint32_t lastCounter = 0;
        double sinceUpdate = 10.0;
        int analysedType = -1;
        float analysedDrive = -1, analysedBias = -1, analysedLevel = -1;
        std::array<float, numHarmonics + 1> harmonicDb {};
        float thdPercent = 0.0f;
    };
}
