#pragma once

// Base for an effect's live display: an espresso panel that animates only while it
// is actually showing on screen, at a fixed frame rate, and draws a small legend.
// Subclasses implement update() (read the DSP state) and paintContent().

#include "Theme.h"

namespace lrc::ui
{
    class VisualizationPanel : public juce::Component, private juce::Timer
    {
    public:
        explicit VisualizationPanel (int framesPerSecond = 60) : fps (framesPerSecond)
        {
            setOpaque (false);
            setInterceptsMouseClicks (false, false);
        }
        ~VisualizationPanel() override { stopTimer(); }

        void setCornerRadius (float r) { corner = r; repaint(); }
        bool isAnimating() const noexcept { return isTimerRunning(); }

        void paint (juce::Graphics& g) override
        {
            const auto r = getLocalBounds().toFloat();
            g.setColour (theme::display);
            g.fillRoundedRectangle (r, corner);
            juce::Graphics::ScopedSaveState s (g);
            juce::Path clip;
            clip.addRoundedRectangle (r, corner);
            g.reduceClipRegion (clip);
            paintContent (g, r);
        }

        // Advances the animation by `seconds` without a timer (tests, screenshots).
        void advance (double seconds) { update (seconds); repaint(); }

        void visibilityChanged() override { updateTimer(); }
        void parentHierarchyChanged() override { updateTimer(); }

    protected:
        virtual void update (double secondsSinceLastFrame) = 0;
        virtual void paintContent (juce::Graphics& g, juce::Rectangle<float> area) = 0;

        // Legend helpers ("LFO" with a dot at the top left, "3 VOICES" at the top right)
        static void drawLegend (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& left,
                                const juce::String& right, juce::Colour dot, float scale = 1.0f)
        {
            const float pad = 16.0f * scale, size = 12.0f * scale;
            g.setFont (theme::caps (size, 0.2f));
            if (left.isNotEmpty())
            {
                const float d = 9.0f * scale;
                g.setColour (dot);
                g.fillEllipse (area.getX() + pad, area.getY() + pad + (size - d) * 0.5f + 1.0f, d, d);
                g.setColour (theme::textOnDark);
                g.drawText (left, juce::Rectangle<float> (area.getX() + pad + d + 7.0f * scale, area.getY() + pad - 2.0f, 200.0f, size + 4.0f),
                            juce::Justification::centredLeft, false);
            }
            if (right.isNotEmpty())
            {
                g.setColour (theme::textOnDark);
                g.drawText (right, juce::Rectangle<float> (area.getRight() - pad - 200.0f, area.getY() + pad - 2.0f, 200.0f, size + 4.0f),
                            juce::Justification::centredRight, false);
            }
        }

    private:
        int fps;
        float corner = 0.0f;
        double lastTime = 0.0;

        void updateTimer()
        {
            // Animate only when on screen; stop when hidden, minimised or detached.
            if (isShowing()) { if (! isTimerRunning()) { lastTime = juce::Time::getMillisecondCounterHiRes(); startTimerHz (fps); } }
            else stopTimer();
        }

        void timerCallback() override
        {
            if (! isShowing()) { stopTimer(); return; }
            const double now = juce::Time::getMillisecondCounterHiRes();
            const double dt = juce::jlimit (0.0, 0.1, (now - lastTime) * 0.001);
            lastTime = now;
            update (dt);
            repaint();
        }
    };
}
