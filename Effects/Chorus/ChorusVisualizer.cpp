#include "ChorusVisualizer.h"

namespace lrc::chorus
{
    using namespace lrc::ui;

    namespace
    {
        double wrapHalf (double x) { return x - std::floor (x + 0.5); }

        // Delay (1..40 ms, log) -> vertical position 0 (bottom) .. 1 (top)
        float delayPosition (float ms)
        {
            return juce::jlimit (0.0f, 1.0f, std::log (juce::jmax (1.0f, ms)) / std::log (40.0f));
        }
    }

    ChorusVisualizer::ChorusVisualizer (const VisualState& s, bool compactStyle)
        : VisualizationPanel (compactStyle ? 30 : 60), state (s), compact (compactStyle)
    {
        setCornerRadius (compactStyle ? 3.0f : 2.0f);
        update (0.0);
    }

    void ChorusVisualizer::update (double dt)
    {
        constexpr auto relaxed = std::memory_order_relaxed;
        const auto counter = state.blockCounter.load (relaxed);
        const bool fresh = counter != lastCounter;
        lastCounter = counter;
        sinceUpdate = fresh ? 0.0 : sinceUpdate + dt;
        running = sinceUpdate < 0.3;   // audio stopped -> LFOs stopped -> curves stop

        algorithm     = juce::jlimit (0, 2, state.algorithm.load (relaxed));
        numVoices     = juce::jlimit (1, maxVoices, state.numVoices.load (relaxed));
        const float maxExc = juce::jmax (1.0e-3f, state.maxExcursionMs.load (relaxed));
        excursionNorm = juce::jlimit (0.0f, 1.0f, state.excursionMs.load (relaxed) / maxExc);
        channelOffset = state.channelOffset.load (relaxed);
        feedback      = state.feedback.load (relaxed);
        mix           = state.mix.load (relaxed);
        delayMs       = state.delayMs.load (relaxed);
        bypassed      = state.bypassed.load (relaxed);

        for (int k = 0; k < numVoices; ++k)
        {
            auto& v = voices[k];
            const auto& sv = state.voices[k];
            v.rate     = sv.rateHz.load (relaxed);
            v.centreMs = sv.centreMs.load (relaxed);
            v.pan      = sv.pan.load (relaxed);
            if (running) v.phase += v.rate * dt;
            if (fresh)
            {
                // Glide towards the published phase (published once per audio block)
                v.published = sv.phase.load (relaxed);
                v.phase += 0.35 * wrapHalf (v.published - v.phase);
            }
            v.phase -= std::floor (v.phase);
        }
    }

    void ChorusVisualizer::paintContent (juce::Graphics& g, juce::Rectangle<float> area)
    {
        const float scale = compact ? 0.62f : 1.0f;
        const auto accent = theme::sage;
        const auto& cfg = getAlgorithmConfig ((Algorithm) algorithm);

        auto plot = area.reduced (compact ? 10.0f : 26.0f, compact ? 10.0f : 22.0f);
        if (! compact)
        {
            drawLegend (g, area, "LFO", juce::String (numVoices) + (numVoices == 1 ? " VOICE" : " VOICES"), accent);
            plot = plot.withTrimmedTop (22.0f).withTrimmedLeft (34.0f);
        }

        const float h = plot.getHeight();
        const float midY = plot.getCentreY();
        const float span = h * 0.30f;                       // range of centre positions
        auto yForCentre = [&] (float ms) { return midY + (0.5f - delayPosition (ms)) * span * 2.0f * 0.6f; };
        // Display curve: sqrt keeps it monotonic and exactly flat at zero depth while
        // making typical (moderate) depths readable; full depth fills the panel.
        const float amp = h * 0.38f * std::sqrt (excursionNorm);
        const float nowX = plot.getX() + plot.getWidth() * 0.80f;

        // Centre delay: dotted line + label on the axis
        const float centreY = yForCentre (delayMs);
        {
            g.setColour (theme::textOnDarkFaint.withAlpha (0.8f));
            const float dash[] = { 1.5f, 5.0f };
            g.drawDashedLine ({ plot.getX(), centreY, plot.getRight(), centreY }, dash, 2, 1.0f);
            if (! compact)
            {
                g.setFont (theme::mono (11.0f));
                g.setColour (theme::textOnDarkDim);
                g.drawText (juce::String (delayMs, delayMs < 10 ? 1 : 0) + " ms",
                            juce::Rectangle<float> (area.getX() + 8.0f, centreY - 8.0f, 50.0f, 16.0f), juce::Justification::centredLeft, false);
                g.fillRect (plot.getX() - 6.0f, centreY - 0.5f, 4.0f, 1.0f);
                // excursion bracket on the axis
                g.setColour (theme::displayLine);
                g.fillRect (plot.getX() - 4.0f, centreY - amp, 1.0f, amp * 2.0f);
            }
        }

        const float brightness = (bypassed ? 0.35f : 1.0f) * (0.55f + 0.45f * juce::jlimit (0.0f, 1.0f, mix * 1.6f));
        const float weight = (compact ? 1.4f : 1.9f) + 1.6f * std::abs (feedback);
        const int steps = juce::jmax (40, (int) (plot.getWidth() / 3.0f));

        auto buildPath = [&] (const Voice& v, double extraPhase, float yCentre, float fromX, float toX)
        {
            juce::Path p;
            for (int i = 0; i <= steps; ++i)
            {
                const float x = fromX + (toX - fromX) * (float) i / (float) steps;
                const double t = (double) ((x - nowX) / plot.getWidth()) * windowSeconds;
                const float m = dsp::lfoValue (cfg.shape, v.phase + extraPhase + v.rate * t);
                const float y = yCentre - amp * m;
                if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
            }
            return p;
        };

        const juce::PathStrokeType stroke (weight, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        const juce::PathStrokeType thin (weight * 0.55f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

        for (int k = numVoices - 1; k >= 0; --k)
        {
            const auto& v = voices[k];
            const auto colour = theme::accentShade (accent, k, numVoices);
            const float yc = yForCentre (v.centreMs);

            // Right channel (stereo phase offset); Dimension's pair is drawn as two voices.
            if (! compact && ! cfg.complementaryPair && std::abs (channelOffset) > 0.002f)
            {
                g.setColour (colour.withAlpha (0.28f * brightness));
                g.strokePath (buildPath (v, channelOffset * 0.5, yc, plot.getX(), plot.getRight()), thin);
            }
            const double leftOffset = cfg.complementaryPair ? 0.0 : -channelOffset * 0.5;
            g.setColour (colour.withAlpha (0.95f * brightness));
            g.strokePath (buildPath (v, leftOffset, yc, plot.getX(), nowX), stroke);
            g.setColour (colour.withAlpha (0.30f * brightness));
            g.strokePath (buildPath (v, leftOffset, yc, nowX, plot.getRight()), stroke);

            // Current position
            const float m = dsp::lfoValue (cfg.shape, v.phase + leftOffset);
            const float d = (compact ? 5.0f : 8.0f) * (0.9f + 0.1f * scale);
            g.setColour (colour.withAlpha (brightness));
            g.fillEllipse (juce::Rectangle<float> (d, d).withCentre ({ nowX, yc - amp * m }));
        }

        if (! compact && bypassed)
        {
            g.setColour (theme::textOnDarkDim);
            g.setFont (theme::caps (12.0f, 0.2f));
            g.drawText ("BYPASSED", area.reduced (16.0f).removeFromBottom (18.0f), juce::Justification::centredRight, false);
        }
    }
}
