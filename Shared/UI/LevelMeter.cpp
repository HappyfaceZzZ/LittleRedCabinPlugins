#include "LevelMeter.h"

namespace lrc::ui
{
    LevelMeter::LevelMeter()
    {
        setInterceptsMouseClicks (false, false);
        setAccessible (false);
    }

    void LevelMeter::pushPeaks (float left, float right, float seconds)
    {
        const float in[2] = { left, right };
        bool changed = false;
        for (int c = 0; c < 2; ++c)
        {
            const float db = juce::jlimit (minDb, 6.0f, (in[c] > 0.0f ? 20.0f * std::log10 (in[c]) : minDb));
            const float fallen = displayDb[c] - 26.0f * seconds;   // 26 dB/s fall-back
            const float next = juce::jmax (db, fallen, minDb);
            if (std::abs (next - displayDb[c]) > 0.05f) changed = true;
            displayDb[c] = next;

            holdTime[c] += seconds;
            if (db >= holdDb[c]) { holdDb[c] = db; holdTime[c] = 0.0f; changed = true; }
            else if (holdTime[c] > 1.5f) { holdDb[c] = juce::jmax (minDb, holdDb[c] - 20.0f * seconds); changed = true; }
        }
        if (changed) repaint();
    }

    float LevelMeter::xFor (float db, juce::Rectangle<float> bar) const
    {
        return bar.getX() + bar.getWidth() * juce::jlimit (0.0f, 1.0f, (db - minDb) / -minDb);
    }

    void LevelMeter::paint (juce::Graphics& g)
    {
        auto r = getLocalBounds().toFloat();
        const float titleW = title.isEmpty() ? 0.0f : 34.0f;
        auto titleArea = r.removeFromLeft (titleW);
        if (titleW > 0)
        {
            g.setColour (theme::textOnDark);
            g.setFont (theme::caps (11.5f, 0.16f));
            g.drawText (title, titleArea, juce::Justification::centredLeft, false);
        }

        auto scaleRow = showScale ? r.removeFromTop (r.getHeight() * 0.36f) : juce::Rectangle<float>();
        auto bars = r;
        const float lw = 14.0f;
        bars.removeFromLeft (lw);
        const float barH = juce::jmin (7.0f, bars.getHeight() * 0.34f);
        const float gap = juce::jmax (3.0f, (bars.getHeight() - 2.0f * barH) / 3.0f);

        if (showScale)
        {
            g.setFont (theme::mono (9.5f));
            g.setColour (theme::textOnDarkDim);
            for (float db : { -60.0f, -48.0f, -36.0f, -24.0f, -18.0f, -12.0f, -6.0f, 0.0f })
            {
                const float x = xFor (db, bars);
                // Narrow meters drop the crowded -18 and -6 labels
                if ((db == -18.0f || db == -6.0f) && bars.getWidth() < 240.0f) continue;
                const juce::String s = db == 0.0f ? "0 dB" : juce::String ((int) db);
                const float w = 30.0f;
                // "0 dB" ends at the bar's end so it never leaves the component
                const auto box = db == 0.0f ? juce::Rectangle<float> (x - w, scaleRow.getY(), w, scaleRow.getHeight())
                                            : juce::Rectangle<float> (x - w * 0.5f, scaleRow.getY(), w, scaleRow.getHeight());
                g.drawText (s, box, db == 0.0f ? juce::Justification::centredRight : juce::Justification::centred, false);
            }
        }

        for (int c = 0; c < 2; ++c)
        {
            const auto bar = juce::Rectangle<float> (bars.getX(), bars.getY() + gap + (float) c * (barH + gap), bars.getWidth(), barH);
            g.setColour (theme::textOnDarkDim);
            g.setFont (theme::caps (9.5f, 0.1f));
            g.drawText (c == 0 ? "L" : "R", juce::Rectangle<float> (bar.getX() - lw, bar.getY() - 3.0f, lw, barH + 6.0f),
                        juce::Justification::centredLeft, false);
            g.setColour (theme::meterTrack);
            g.fillRect (bar);
            const float x = xFor (displayDb[c], bar);
            g.setColour (displayDb[c] > -0.1f ? theme::terracotta : accent);
            g.fillRect (bar.withRight (x));
            if (holdDb[c] > minDb + 0.5f)
            {
                const float hx = xFor (holdDb[c], bar);
                g.setColour (holdDb[c] > -0.1f ? theme::terracotta : theme::textOnDark);
                g.fillRect (hx - 1.0f, bar.getY(), 1.5f, bar.getHeight());
            }
        }
    }
}
