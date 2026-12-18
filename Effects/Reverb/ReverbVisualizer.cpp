#include "ReverbVisualizer.h"

namespace lrc::reverb
{
    using namespace lrc::ui;

    namespace
    {
        constexpr float floorDb = -60.0f;      // the bottom of the display
        constexpr float hiddenDb = -80.0f;     // the curves carry on below it, out of sight
        constexpr float bloomMax = 2.5f;
    }

    ReverbVisualizer::ReverbVisualizer (const VisualState& s) : VisualizationPanel (30), state (s) {}

    float ReverbVisualizer::envelopeDb (float t, int band) const noexcept
    {
        t -= preDelayMs * 0.001f;
        if (t < 0.0f) return hiddenDb;
        const auto bands = decayBands (air);
        const float ring = decay * (band == 0 ? bands.lowMultiplier : bands.highMultiplier);
        // Frozen: the curtain stays where it is
        float level = -60.0f * t / std::max (0.05f, ring) * (1.0f - freeze);

        switch ((Mode) mode)
        {
            case Mode::bloom:
            case Mode::cloud:
            {
                // The input enters over the bloom time, louder and louder (power ~ (tau / b)^3),
                // and every part decays from when it entered
                const float b = (Mode) mode == Mode::cloud ? 0.1f + 0.3f * glow : 0.15f + (bloomMax - 0.15f) * std::pow (glow, 1.2f);
                double sum = 0.0, total = 0.0;
                constexpr int steps = 32;
                for (int k = 1; k <= steps; ++k)
                {
                    const float tau = b * (float) k / steps;
                    const double w = std::pow ((double) k / steps, 3.0);
                    total += w;
                    if (tau <= t) sum += w * std::pow (10.0, -6.0 * (t - tau) / std::max (0.05f, ring) * (1.0f - freeze));
                }
                level = (float) (10.0 * std::log10 (std::max (1.0e-9, sum / total)));
                break;
            }
            case Mode::swell:
            {
                const float s = 0.1f + 2.4f * std::pow (glow, 1.3f);
                const float rise = std::sin (0.5f * juce::MathConstants<float>::pi * std::min (1.0f, t / s));
                level += 20.0f * std::log10 (std::max (1.0e-3f, rise * rise));
                break;
            }
            case Mode::echo:
            {
                // The repeats stand out above the tail at the head times
                const float head = 0.11f + 0.32f * size;
                float bump = 0.0f;
                for (float h : { 1.0f, 1.62f, 2.35f })
                    for (int k = 0; k < 4; ++k)
                    {
                        const float at = head * h * (float) (k + 1);
                        const float d = (t - at) / 0.03f;
                        bump = std::max (bump, std::exp (-d * d) * std::pow (0.15f + 0.55f * glow, (float) k) * (1.0f - 0.25f * (h - 1.0f)));
                    }
                level = std::max (level - 6.0f, level - 6.0f + 20.0f * std::log10 (1.0f + 3.0f * bump));
                break;
            }
            case Mode::shimmer: case Mode::chorale:
            default:
                if (t < 0.03f) level += 20.0f * std::log10 (std::max (1.0e-3f, t / 0.03f));   // the diffusion builds
                break;
        }
        return std::max (hiddenDb, level);
    }

    juce::String ReverbVisualizer::getLeftLegend() const
    {
        if (freeze > 0.5f) return "FROZEN";
        return "DECAY " + juce::String (decay, decay < 10.0f ? 1 : 0) + " S";
    }

    juce::String ReverbVisualizer::getRightLegend() const
    {
        switch ((Mode) mode)
        {
            case Mode::shimmer: return glow > 0.6f ? "+12 +19 ST" : "+12 ST";
            case Mode::bloom:   return "BLOOM " + juce::String (0.15f + (bloomMax - 0.15f) * std::pow (glow, 1.2f), 1) + " S";
            case Mode::cloud:   return "HAZE " + juce::String (juce::roundToInt (glow * 100.0f)) + "%";
            case Mode::chorale: return vowel < 0.5f ? "OO" : vowel < 1.5f ? "OH" : "AH";
            case Mode::swell:   return "SWELL " + juce::String (0.1f + 2.4f * std::pow (glow, 1.3f), 1) + " S";
            case Mode::echo:    return "ECHO " + juce::String (juce::roundToInt ((0.11f + 0.32f * size) * 1000.0f)) + " MS";
            default:            return {};
        }
    }

    void ReverbVisualizer::update (double dt)
    {
        constexpr auto relaxed = std::memory_order_relaxed;
        const auto counter = state.blockCounter.load (relaxed);
        const bool fresh = counter != lastCounter;
        lastCounter = counter;
        sinceUpdate = fresh ? 0.0 : sinceUpdate + dt;
        running = sinceUpdate < 0.3;

        mode = juce::jlimit (0, numModes - 1, state.mode.load (relaxed));
        decay = juce::jlimit (minDecaySeconds, maxDecaySeconds, state.decaySeconds.load (relaxed));
        size = juce::jlimit (0.0f, 1.0f, state.size.load (relaxed));
        glow = juce::jlimit (0.0f, 1.0f, state.glow.load (relaxed));
        air = juce::jlimit (-1.0f, 1.0f, state.air.load (relaxed));
        preDelayMs = juce::jlimit (0.0f, 250.0f, state.preDelayMs.load (relaxed));
        freeze = juce::jlimit (0.0f, 1.0f, state.freeze.load (relaxed));
        vowel = juce::jlimit (0.0f, 2.0f, state.vowel.load (relaxed));
        bypassed = state.bypassed.load (relaxed);

        // How bright the curtains are: the tail level while audio runs (fast up, slow down)
        const float tail = running && ! bypassed ? juce::jlimit (0.0f, 1.0f, state.tailLevel.load (relaxed) * 3.0f) : 0.0f;
        activity = tail > activity ? tail : activity * (float) std::exp (-dt / 0.8);
        phase += (float) dt * (0.35f + 0.6f * activity);
        if (phase > 1000.0f) phase -= 1000.0f;

        // The view: the longer band's decay plus the start, from 2 s to 20 s
        const auto bands = decayBands (air);
        const float longest = decay * std::max (bands.lowMultiplier, bands.highMultiplier);
        float start = preDelayMs * 0.001f;
        if ((Mode) mode == Mode::bloom) start += 0.15f + (bloomMax - 0.15f) * std::pow (glow, 1.2f);
        if ((Mode) mode == Mode::cloud) start += 0.1f + 0.3f * glow;
        if ((Mode) mode == Mode::swell) start += 0.1f + 2.4f * std::pow (glow, 1.3f);
        const float target = juce::jlimit (2.0f, 20.0f, (longest + start) * 1.1f);
        viewSeconds += (target - viewSeconds) * (float) (1.0 - std::exp (-dt / 0.2));
    }

    void ReverbVisualizer::paintContent (juce::Graphics& g, juce::Rectangle<float> area)
    {
        const float scale = area.getHeight() / 234.0f;
        const auto plot = area.reduced (18.0f * scale, 0.0f).withTrimmedTop (40.0f * scale).withTrimmedBottom (24.0f * scale);
        const auto xOf = [&] (float t) { return plot.getX() + plot.getWidth() * t / viewSeconds; };
        const auto yOf = [&] (float dbv) { return plot.getY() + plot.getHeight() * (dbv / floorDb); };

        // Grid: -20 / -40 dB, a line per second (per 5 s on long views)
        g.setColour (theme::displayGrid);
        for (float d : { -20.0f, -40.0f })
            g.fillRect (plot.getX(), yOf (d), plot.getWidth(), 1.0f);
        const float stepS = viewSeconds > 10.0f ? 5.0f : viewSeconds > 5.0f ? 2.0f : 1.0f;
        g.setFont (theme::mono (10.0f * scale));
        for (float t = stepS; t < viewSeconds; t += stepS)
        {
            g.setColour (theme::displayGrid);
            g.fillRect (xOf (t), plot.getY(), 1.0f, plot.getHeight());
            g.setColour (theme::textOnDarkFaint);
            g.drawText (juce::String (juce::roundToInt (t)) + " s", juce::Rectangle<float> (xOf (t) - 30.0f, plot.getBottom() + 4.0f * scale, 60.0f, 14.0f * scale),
                        juce::Justification::centred, false);
        }

        const float bright = bypassed ? 0.35f : 0.55f + 0.45f * activity;

        const auto ribbon = [&] (int band, juce::Colour c, float lift, float alpha)
        {
            const int steps = juce::jmax (40, (int) (plot.getWidth() / (3.0f * scale)));
            juce::Path top;
            for (int i = 0; i <= steps; ++i)
            {
                const float t = viewSeconds * (float) i / (float) steps;
                const float wave = 1.6f * scale * std::sin (6.2832f * (0.9f * phase + 3.0f * t / viewSeconds + 0.3f * band));
                const float y = yOf (std::min (0.0f, envelopeDb (t, band) + lift)) + wave;
                if (i == 0) top.startNewSubPath (xOf (t), y); else top.lineTo (xOf (t), y);
            }
            juce::Path fill (top);
            fill.lineTo (plot.getRight(), plot.getBottom());
            fill.lineTo (plot.getX(), plot.getBottom());
            fill.closeSubPath();
            g.setGradientFill (juce::ColourGradient (c.withAlpha (0.42f * alpha * bright), 0.0f, plot.getY(),
                                                     c.withAlpha (0.0f), 0.0f, plot.getBottom(), false));
            g.fillPath (fill);

            // Curtain lines rippling down from the edge
            const float spacing = 7.0f * scale;
            for (float x = plot.getX() + spacing * (0.5f + 0.5f * (float) band); x < plot.getRight(); x += spacing)
            {
                const float t = (x - plot.getX()) / plot.getWidth() * viewSeconds;
                const float yTop = yOf (std::min (0.0f, envelopeDb (t, band) + lift));
                if (yTop >= plot.getBottom() - 1.0f) continue;
                const float flicker = 0.5f + 0.5f * std::sin (6.2832f * (1.3f * phase + 0.11f * x / scale + 0.5f * band));
                const float len = (plot.getBottom() - yTop) * (0.35f + 0.4f * flicker);
                g.setGradientFill (juce::ColourGradient (c.withAlpha (0.55f * alpha * bright * (0.4f + 0.6f * flicker)), x, yTop,
                                                         c.withAlpha (0.0f), x, yTop + len, false));
                g.fillRect (x, yTop, 1.2f * scale, len);
            }
            g.setColour (c.withAlpha (0.9f * alpha * bright));
            g.strokePath (top, juce::PathStrokeType (1.6f * scale, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };

        {
            // The curtains stay inside the plot (they run on below its floor, out of sight)
            juce::Graphics::ScopedSaveState clipToPlot (g);
            g.reduceClipRegion (plot.withTop (plot.getY() - 8.0f * scale).toNearestInt());
            ribbon (0, theme::sage, 0.0f, 1.0f);
            ribbon (1, theme::mustard, -4.0f, 0.9f);
            if ((Mode) mode == Mode::shimmer && glow > 0.02f)
            {
                ribbon (1, theme::terracotta, -14.0f + 8.0f * glow, 0.4f + 0.5f * glow);
                if (glow > 0.6f) ribbon (0, theme::mustard, -24.0f + 10.0f * glow, 0.5f * glow);
            }
        }

        drawLegend (g, area, getLeftLegend(), getRightLegend(), freeze > 0.5f ? theme::mustard : theme::sage, scale);
    }
}
