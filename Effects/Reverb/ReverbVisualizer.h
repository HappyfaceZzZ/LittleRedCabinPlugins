#pragma once

// The Norrsken display: the shape of the tail, drawn from the real DSP state
// (VisualState atomics published by the audio thread once per block).
//
//   The tail over time, as aurora curtains: the low end (sage) and the top (gold) each
//   fall at the rate Decay and Air give them, after the pre-delay, with the mode's own
//   start (Bloom and Swell rise, Echo shows its repeats, Shimmer adds fainter octaves
//   above). Thin curtain lines ripple across it, brighter while the tail is sounding.
//   Frozen, the curtains stay up. The legend reads the decay (or FROZEN) on the left
//   and the mode's own value on the right (the vowel in Chorale, the head time in Echo).

#include "ReverbProcessor.h"
#include "../../Shared/UI/VisualizationPanel.h"

namespace lrc::reverb
{
    class ReverbVisualizer : public ui::VisualizationPanel
    {
    public:
        explicit ReverbVisualizer (const VisualState& state);

        // Level of one band (0 = low end, 1 = top) at `seconds` after a note, in dB
        // (0 at the loudest), as the display draws it. Tests check it against the DSP.
        float envelopeDb (float seconds, int band) const noexcept;
        float getViewSeconds() const noexcept { return viewSeconds; }
        juce::String getRightLegend() const;
        juce::String getLeftLegend() const;
        float getActivity() const noexcept { return activity; }

    protected:
        void update (double seconds) override;
        void paintContent (juce::Graphics& g, juce::Rectangle<float> area) override;

    private:
        const VisualState& state;
        int mode = 0;
        float decay = 4.5f, size = 0.6f, glow = 0.5f, air = 0.2f, preDelayMs = 20.0f, freeze = 0.0f, vowel = 0.0f;
        float viewSeconds = 6.0f, activity = 0.0f, phase = 0.0f;
        bool running = false, bypassed = false;
        std::uint32_t lastCounter = 0;
        double sinceUpdate = 10.0;
    };
}
