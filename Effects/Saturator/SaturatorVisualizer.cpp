#include "SaturatorVisualizer.h"

namespace lrc::saturator
{
    using namespace lrc::ui;

    namespace
    {
        constexpr int analysisSize = 64;           // samples per sine period for the harmonics
        constexpr float idleLevel = 0.5f;          // -6 dBFS when no audio runs
        constexpr float floorDb = -60.0f;          // bottom of the harmonic bars
    }

    SaturatorVisualizer::SaturatorVisualizer (const VisualState& s) : VisualizationPanel (30), state (s)
    {
        harmonicDb.fill (floorDb);
        analyse();
    }

    float SaturatorVisualizer::curve (float x) const noexcept
    {
        return transferCurve ((SatType) type, drive, bias, x);
    }

    void SaturatorVisualizer::update (double dt)
    {
        constexpr auto relaxed = std::memory_order_relaxed;
        const auto counter = state.blockCounter.load (relaxed);
        const bool fresh = counter != lastCounter;
        lastCounter = counter;
        sinceUpdate = fresh ? 0.0 : sinceUpdate + dt;
        running = sinceUpdate < 0.3;

        type = juce::jlimit (0, numTypes - 1, state.type.load (relaxed));
        drive = juce::jlimit (0.0f, 1.0f, state.drive.load (relaxed));
        bias = juce::jlimit (0.0f, 1.0f, state.bias.load (relaxed));
        mix = juce::jlimit (0.0f, 1.0f, state.mix.load (relaxed));
        bypassed = state.bypassed.load (relaxed);

        // The input level: fast up, slow down (about 300 ms), so the dot is readable
        const float in = state.inputLevel.load (relaxed);
        peakLevel = in > peakLevel ? in : peakLevel * (float) std::exp (-dt / 0.3);
        const float target = running ? juce::jlimit (0.005f, 1.0f, peakLevel) : idleLevel;
        level += (target - level) * (float) (1.0 - std::exp (-dt / 0.08));
        analyse();
    }

    void SaturatorVisualizer::analyse()
    {
        if (type == analysedType && drive == analysedDrive && bias == analysedBias && std::abs (level - analysedLevel) < 1.0e-3f)
            return;
        analysedType = type; analysedDrive = drive; analysedBias = bias; analysedLevel = level;

        // Scale so the curve fills the box over the input range -1..1
        float m = 1.0e-6f;
        for (int i = 0; i <= 64; ++i) m = std::max (m, std::abs (curve (-1.0f + 2.0f * (float) i / 64.0f)));
        scale = 1.0f / m;

        // Harmonics of one period of a sine at the current level
        std::array<float, analysisSize> y {};
        for (int n = 0; n < analysisSize; ++n)
            y[(size_t) n] = curve (level * std::sin (juce::MathConstants<float>::twoPi * (float) n / analysisSize));
        std::array<float, numHarmonics + 1> amp {};
        for (int k = 1; k <= numHarmonics; ++k)
        {
            float re = 0, im = 0;
            for (int n = 0; n < analysisSize; ++n)
            {
                const float w = juce::MathConstants<float>::twoPi * (float) (k * n) / analysisSize;
                re += y[(size_t) n] * std::cos (w);
                im += y[(size_t) n] * std::sin (w);
            }
            amp[(size_t) k] = 2.0f * std::sqrt (re * re + im * im) / analysisSize;
        }
        float sum = 0;
        for (int k = 2; k <= numHarmonics; ++k)
        {
            harmonicDb[(size_t) k] = juce::jmax (floorDb, 20.0f * std::log10 (juce::jmax (1.0e-10f, amp[(size_t) k] / juce::jmax (1.0e-9f, amp[1]))));
            sum += amp[(size_t) k] * amp[(size_t) k];
        }
        thdPercent = 100.0f * std::sqrt (sum) / juce::jmax (1.0e-9f, amp[1]);
    }

    void SaturatorVisualizer::paintContent (juce::Graphics& g, juce::Rectangle<float> area)
    {
        const float dim = bypassed ? 0.45f : 1.0f;
        juce::String thd;
        thd << "THD " << (thdPercent < 10.0f ? juce::String (thdPercent, 1) : juce::String (juce::roundToInt (thdPercent))) << " %";
        drawLegend (g, area, "CURVE", thd, theme::terracotta);

        // Short (advanced open): the HARMONICS caption moves into the bars, one dB line
        const bool compact = area.getHeight() < 180.0f;
        auto content = area.reduced (24.0f, 0.0f).withTrimmedTop (compact ? 40.0f : 46.0f).withTrimmedBottom (compact ? 10.0f : 20.0f);
        const float side = juce::jmin (content.getHeight(), content.getWidth() * 0.4f);
        const auto box = content.removeFromLeft (side).withSizeKeepingCentre (side, side);
        content.removeFromLeft (36.0f);

        // --- CURVE -------------------------------------------------------------------
        g.setColour (theme::displayGrid);
        g.drawRect (box, 1.0f);
        g.drawLine (box.getCentreX(), box.getY(), box.getCentreX(), box.getBottom(), 1.0f);
        g.drawLine (box.getX(), box.getCentreY(), box.getRight(), box.getCentreY(), 1.0f);

        auto toScreen = [&] (float x, float y)
        {
            return juce::Point<float> (box.getCentreX() + x * box.getWidth() * 0.5f,
                                       box.getCentreY() - juce::jlimit (-1.0f, 1.0f, y * scale * 0.92f) * box.getHeight() * 0.5f);
        };

        // Clean: the curve's own slope at zero, as a straight line
        const float slope = (curve (0.001f) - curve (-0.001f)) / 0.002f;
        {
            juce::Path clean;
            const float reach = juce::jmin (1.0f, 1.0f / juce::jmax (1.0e-6f, std::abs (slope * scale * 0.92f)));
            clean.startNewSubPath (toScreen (-reach, -reach * slope));
            clean.lineTo (toScreen (reach, reach * slope));
            const float dashes[] { 4.0f, 5.0f };
            juce::Path dashed;
            juce::PathStrokeType (1.0f).createDashedStroke (dashed, clean, dashes, 2);
            g.setColour (theme::textOnDarkFaint);
            g.fillPath (dashed);
        }

        juce::Path p;
        for (int i = 0; i <= 160; ++i)
        {
            const float x = -1.0f + 2.0f * (float) i / 160.0f;
            const auto pt = toScreen (x, curve (x));
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        g.setColour (theme::terracotta.withMultipliedAlpha (dim));
        g.strokePath (p, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // The input level riding the curve (both signs: a sine swings both ways)
        for (float sign : { 1.0f, -1.0f })
        {
            const auto pt = toScreen (sign * level, curve (sign * level));
            g.setColour (theme::textOnDark.withMultipliedAlpha (dim * (running ? 1.0f : 0.5f)));
            g.fillEllipse (pt.x - 4.5f, pt.y - 4.5f, 9.0f, 9.0f);
        }

        g.setFont (theme::mono (10.0f));
        g.setColour (theme::textOnDarkFaint);
        if (! compact) g.drawText ("IN", box.withTop (box.getBottom() + 4.0f).withHeight (14.0f), juce::Justification::centredRight, false);
        g.drawText ("OUT", juce::Rectangle<float> (box.getX() - 30.0f, box.getY(), 26.0f, 14.0f), juce::Justification::centredRight, false);

        // --- HARMONICS ---------------------------------------------------------------
        auto bars = content.withTrimmedRight (4.0f);
        g.setFont (theme::caps (compact ? 10.0f : 12.0f, 0.2f));
        g.setColour (theme::textOnDark);
        if (compact)
            g.drawText ("HARMONICS", bars.withHeight (14.0f), juce::Justification::centredLeft, false);
        else
        {
            g.drawText ("HARMONICS", bars.removeFromTop (16.0f).translated (0.0f, -2.0f), juce::Justification::centredLeft, false);
            bars.removeFromTop (10.0f);
        }
        auto labels = bars.removeFromBottom (16.0f);

        // dB grid
        g.setFont (theme::mono (10.0f));
        for (float dbLine : { -20.0f, -40.0f })
        {
            if (compact && dbLine < -30.0f) continue;
            const float y = bars.getY() + bars.getHeight() * (dbLine / floorDb);
            g.setColour (theme::displayGrid);
            g.drawLine (bars.getX(), y, bars.getRight(), y, 1.0f);
            g.setColour (theme::textOnDarkFaint);
            g.drawText (juce::String ((int) dbLine), juce::Rectangle<float> (bars.getRight() - 40.0f, y - 14.0f, 40.0f, 12.0f),
                        juce::Justification::centredRight, false);
        }

        const int count = numHarmonics - 1;
        const float slot = bars.getWidth() / (float) count;
        for (int k = 2; k <= numHarmonics; ++k)
        {
            const float x = bars.getX() + slot * (float) (k - 2);
            const float h = bars.getHeight() * (1.0f - harmonicDb[(size_t) k] / floorDb);
            const auto bar = juce::Rectangle<float> (x + slot * 0.22f, bars.getBottom() - h, slot * 0.56f, h);
            g.setColour ((k % 2 == 0 ? theme::mustard : theme::terracotta).withMultipliedAlpha (dim));
            if (h > 0.5f) g.fillRoundedRectangle (bar, juce::jmin (3.0f, bar.getWidth() * 0.3f));
            g.setColour (theme::textOnDarkFaint);
            g.drawText (juce::String (k), juce::Rectangle<float> (x, labels.getY() + 2.0f, slot, 12.0f), juce::Justification::centred, false);
        }
        g.setColour (theme::displayLine);
        g.drawLine (bars.getX(), bars.getBottom(), bars.getRight(), bars.getBottom(), 1.0f);
        juce::ignoreUnused (mix);
    }
}
