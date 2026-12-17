#include "DelayVisualizer.h"

namespace lrc::delay
{
    using namespace lrc::ui;

    namespace
    {
        constexpr float floorDb = 48.0f;   // bars show the top 48 dB of the decay

        float levelToNorm (float level)
        {
            if (level <= 0.0f) return 0.0f;
            return juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (level) + floorDb) / floorDb);
        }

        juce::String timeText (float ms)
        {
            if (ms < 1000.0f) return juce::String (juce::roundToInt (ms)) + " MS";
            return juce::String (ms * 0.001f, 2) + " S";
        }
    }

    DelayVisualizer::DelayVisualizer (const VisualState& s, bool compactStyle)
        : VisualizationPanel (compactStyle ? 30 : 60), state (s), compact (compactStyle)
    {
        setCornerRadius (compactStyle ? 3.0f : 2.0f);
        historyTime.fill (-1.0e9);
        update (0.0);
    }

    void DelayVisualizer::update (double dt)
    {
        constexpr auto relaxed = std::memory_order_relaxed;
        const auto counter = state.blockCounter.load (relaxed);
        const bool fresh = counter != lastCounter;
        lastCounter = counter;
        sinceUpdate = fresh ? 0.0 : sinceUpdate + dt;
        running = sinceUpdate < 0.3;   // audio stopped -> nothing comes round any more

        algorithm  = juce::jlimit (0, numAlgorithms - 1, state.algorithm.load (relaxed));
        timeL      = juce::jmax (1.0f, state.timeMsL.load (relaxed));
        timeR      = juce::jmax (1.0f, state.timeMsR.load (relaxed));
        loopGain   = juce::jlimit (0.0f, 1.0f, state.loopGain.load (relaxed));
        tone       = state.toneTilt.load (relaxed);
        stereo     = state.stereo.load (relaxed);
        pingPong   = state.pingPong.load (relaxed);
        freeze     = state.freeze.load (relaxed);
        blur       = state.blur.load (relaxed);
        modulation = state.modulation.load (relaxed);
        duckGain   = state.duckGain.load (relaxed);
        mix        = state.mix.load (relaxed);
        bypassed   = state.bypassed.load (relaxed);
        synced     = state.synced.load (relaxed);

        if (running)
        {
            clock += dt;
            const float level = state.inputLevel.load (relaxed);
            historyHead = (historyHead + 1) % historySize;
            historyLevel[(size_t) historyHead] = level;
            historyTime[(size_t) historyHead] = clock;
            recentPeak = juce::jmax (0.01f, level, recentPeak * (float) std::exp (-dt / 3.0));
        }
        computeEchoes();
    }

    float DelayVisualizer::inputLevelAgo (double seconds) const noexcept
    {
        const double target = clock - seconds;
        for (int k = 0; k < historySize; ++k)
        {
            const int i = (historyHead - k + historySize) % historySize;
            if (historyTime[(size_t) i] <= target) return historyLevel[(size_t) i];
        }
        return 0.0f;
    }

    // Follows a sound through the feedback matrix (same routing as the DSP: the input
    // goes in by Width, each pass feeds back (1 - pp) to its own side and pp across),
    // with the loop's own losses estimated per algorithm and Tone.
    void DelayVisualizer::computeEchoes()
    {
        struct Write { float t, amp; int lane; };
        std::array<Write, 32> frontier {}, next {};
        int nf = 0;

        const float pp = juce::jlimit (0.0f, 1.0f, pingPong);
        const float st = juce::jlimit (0.0f, 1.0f, stereo);
        const float times[2] = { timeL * 0.001f, timeR * 0.001f };
        const bool frozen = freeze >= 0.5f;
        const float builtInLoss = algorithm == 0 ? 0.93f : algorithm == 2 ? 0.95f : 1.0f;
        const float g = frozen ? 1.0f : loopGain * builtInLoss * (1.0f - 0.18f * std::abs (tone));

        // a centred (mono) sound
        frontier[(size_t) nf++] = { 0.0f, 1.0f, 0 };
        if (1.0f - pp > 0.001f) frontier[(size_t) nf++] = { 0.0f, 1.0f - pp, 1 };

        numEchoes = 0;
        auto addEcho = [this] (float t, float level, int lane, int pass)
        {
            for (int i = 0; i < numEchoes; ++i)
            {
                auto& e = echoes[(size_t) i];
                if (e.lane == lane && std::abs (e.seconds - t) < 0.0005f) { e.level += level; return; }
            }
            if (numEchoes < maxEchoes) echoes[(size_t) numEchoes++] = { t, level, lane, pass };
        };

        for (int pass = 1; pass <= 24 && nf > 0 && numEchoes < maxEchoes; ++pass)
        {
            int nn = 0;
            auto push = [&] (float t, float amp, int lane)
            {
                if (amp < 0.001f) return;   // -60 dB
                for (int i = 0; i < nn; ++i)
                    if (next[(size_t) i].lane == lane && std::abs (next[(size_t) i].t - t) < 0.0005f) { next[(size_t) i].amp += amp; return; }
                if (nn < (int) next.size()) next[(size_t) nn++] = { t, amp, lane };
            };
            for (int i = 0; i < nf; ++i)
            {
                const auto& w = frontier[(size_t) i];
                const float t = w.t + times[w.lane];
                // the output narrows towards mono below Width 50 %
                addEcho (t, w.amp * (1.0f + st) * 0.5f, w.lane, pass);
                if (st < 0.999f) addEcho (t, w.amp * (1.0f - st) * 0.5f, 1 - w.lane, pass);
                push (t, w.amp * g * (1.0f - pp), w.lane);
                push (t, w.amp * g * pp, 1 - w.lane);
            }
            // keep the loudest paths
            std::sort (next.begin(), next.begin() + nn, [] (const Write& a, const Write& b) { return a.amp > b.amp; });
            nf = juce::jmin (nn, 16);
            std::copy (next.begin(), next.begin() + nf, frontier.begin());
        }

        // Window: up to where the repeats fall below -48 dB (at most 10 passes), 0.25..8 s
        float last = juce::jmax (times[0], times[1]);
        for (int i = 0; i < numEchoes; ++i)
            if (echoes[(size_t) i].pass <= 10 && echoes[(size_t) i].level > 0.004f)
                last = juce::jmax (last, echoes[(size_t) i].seconds);
        windowSeconds = juce::jlimit (0.25f, 8.0f, last * 1.12f);
    }

    void DelayVisualizer::paintContent (juce::Graphics& g, juce::Rectangle<float> area)
    {
        const auto accent = theme::mustard;
        const bool frozen = freeze >= 0.5f;

        // A short panel (the advanced view) keeps the legend but drops the axis texts.
        const bool small = ! compact && area.getHeight() < 120.0f;
        const bool labels = ! compact && ! small;
        auto plot = area.reduced (compact ? 10.0f : 26.0f, compact ? 8.0f : small ? 6.0f : 20.0f);
        if (! compact)
        {
            juce::String right;
            if (frozen) right = "FROZEN";
            else
            {
                right = std::abs (timeL - timeR) < 0.5f ? timeText (timeL)
                                                        : "L " + timeText (timeL).upToFirstOccurrenceOf (" ", false, false)
                                                          + " / R " + timeText (timeR);
                if (synced) right = "SYNC  " + right;
            }
            drawLegend (g, area, legendTitle, right, accent);
            plot = small ? plot.withTrimmedTop (30.0f).withTrimmedLeft (24.0f)
                         : plot.withTrimmedTop (22.0f).withTrimmedLeft (24.0f).withTrimmedBottom (14.0f);
        }

        const float midY = plot.getCentreY();
        const float laneH = plot.getHeight() * 0.5f - 2.0f;
        const float inX = plot.getX() + (compact ? 4.0f : 6.0f);
        const float x0 = inX + (compact ? 8.0f : 14.0f);
        auto xFor = [&] (float t) { return x0 + (plot.getRight() - x0) * t / windowSeconds; };

        // Time grid
        {
            float step = 0.01f;
            for (float s : { 0.01f, 0.025f, 0.05f, 0.1f, 0.25f, 0.5f, 1.0f, 2.0f })
            {
                step = s;
                if (windowSeconds / s <= (labels ? 8.0f : 4.0f)) break;
            }
            const float dash[] = { 1.5f, 5.0f };
            for (float t = step; t < windowSeconds; t += step)
            {
                const float x = xFor (t);
                g.setColour (theme::displayGrid);
                g.drawDashedLine ({ x, plot.getY(), x, plot.getBottom() }, dash, 2, 1.0f);
                if (labels)
                {
                    g.setColour (theme::textOnDarkFaint);
                    g.setFont (theme::mono (10.0f));
                    const auto text = t < 1.0f ? juce::String (juce::roundToInt (t * 1000.0f)) + " ms" : juce::String (t, t == std::floor (t) ? 0 : 1) + " s";
                    g.drawText (text, juce::Rectangle<float> (x - 30.0f, plot.getBottom() + 2.0f, 60.0f, 12.0f), juce::Justification::centred, false);
                }
            }
        }

        // Centre line between the lanes, lane names
        g.setColour (theme::displayLine);
        g.fillRect (plot.getX(), midY - 0.5f, plot.getWidth(), 1.0f);
        if (labels)
        {
            g.setColour (theme::textOnDarkFaint);
            g.setFont (theme::caps (10.0f, 0.2f));
            g.drawText ("L", juce::Rectangle<float> (area.getX() + 14.0f, midY - laneH * 0.5f - 7.0f, 16.0f, 14.0f), juce::Justification::centred, false);
            g.drawText ("R", juce::Rectangle<float> (area.getX() + 14.0f, midY + laneH * 0.5f - 7.0f, 16.0f, 14.0f), juce::Justification::centred, false);
        }

        const float brightness = (bypassed ? 0.35f : 1.0f) * (0.55f + 0.45f * juce::jlimit (0.0f, 1.0f, mix * 1.6f));
        const float barW = compact ? 2.5f : 4.0f;

        // The dry sound at 0
        {
            const float now = historyLevel[(size_t) historyHead];
            const float h = juce::jmax (1.5f, laneH * levelToNorm (now));
            g.setColour (theme::textOnDarkDim.withAlpha (0.8f * brightness));
            g.fillRoundedRectangle (inX - barW * 0.5f, midY - h, barW, h * 2.0f, barW * 0.5f);
            if (labels)
            {
                g.setColour (theme::textOnDarkFaint);
                g.setFont (theme::caps (9.0f, 0.15f));
                g.drawText ("IN", juce::Rectangle<float> (inX - 12.0f, plot.getBottom() + 2.0f, 24.0f, 12.0f), juce::Justification::centred, false);
            }
        }

        // The repeats
        for (int i = 0; i < numEchoes; ++i)
        {
            const auto& e = echoes[(size_t) i];
            if (e.seconds > windowSeconds) continue;
            const float norm = levelToNorm (e.level);
            if (norm <= 0.0f) continue;
            const float h = juce::jmax (1.5f, laneH * norm);

            float live = frozen ? 1.0f : juce::jlimit (0.0f, 1.0f, inputLevelAgo (e.seconds) / recentPeak);
            live *= juce::jlimit (0.0f, 1.0f, duckGain);
            const float alpha = (0.38f + 0.62f * live) * brightness;

            // Tape / Digital modulation sways the repeats a little (more on later passes)
            const float sway = algorithm == 2 ? 0.0f
                             : modulation * (algorithm == 0 ? 3.0f : 1.5f) * (compact ? 0.6f : 1.0f)
                               * std::sqrt ((float) e.pass) * (float) std::sin (clock * 2.0 * juce::MathConstants<double>::pi * 0.7 + e.pass * 1.3);
            const float x = xFor (e.seconds) + sway;
            const float top = e.lane == 0 ? midY - h - 1.0f : midY + 1.0f;

            if (blur > 0.01f)
            {
                // Diffuse: a soft, ever wider smear around the repeat
                const float w = juce::jmin (compact ? 22.0f : 44.0f, barW + blur * (float) e.pass * (compact ? 2.0f : 4.0f));
                for (int k = 3; k >= 1; --k)
                {
                    const float kw = w * (float) k / 3.0f;
                    g.setColour (accent.withAlpha (alpha * 0.22f));
                    g.fillRoundedRectangle (x - kw * 0.5f, top + (e.lane == 0 ? h * (1.0f - (float) k / 3.0f) * 0.3f : 0.0f),
                                            kw, h * (0.7f + 0.1f * (float) k), juce::jmin (kw, h) * 0.5f);
                }
                g.setColour (accent.withAlpha (alpha * 0.8f));
                g.fillRoundedRectangle (x - 1.0f, top, 2.0f, h, 1.0f);
            }
            else
            {
                g.setColour (accent.withAlpha (alpha));
                g.fillRoundedRectangle (x - barW * 0.5f, top, barW, h, barW * 0.5f);
            }
        }

        if (! compact && bypassed)
        {
            g.setColour (theme::textOnDarkDim);
            g.setFont (theme::caps (12.0f, 0.2f));
            g.drawText ("BYPASSED", area.reduced (16.0f).removeFromBottom (18.0f).translated (0.0f, -14.0f),
                        juce::Justification::centredRight, false);
        }
    }
}
