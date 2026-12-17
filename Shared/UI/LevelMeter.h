#pragma once

// Horizontal stereo peak meter for the dark footer: L/R bars with a dB scale above
// (-60..0 dB), peak-hold line and smooth fall-back. The owner feeds it linear peak
// values (e.g. read-and-reset atomics from the audio thread) at UI rate.

#include "Theme.h"

namespace lrc::ui
{
    class LevelMeter : public juce::Component
    {
    public:
        LevelMeter();
        void setTitle (const juce::String& t) { title = t; repaint(); }
        void setAccent (juce::Colour c)       { accent = c; repaint(); }
        void setShowScale (bool s)            { showScale = s; repaint(); }

        // Called at UI rate with the peak since the last call (linear) and the elapsed time.
        void pushPeaks (float left, float right, float seconds);
        float getDisplayedDb (int ch) const   { return displayDb[juce::jlimit (0, 1, ch)]; }

        void paint (juce::Graphics&) override;

        static constexpr float minDb = -60.0f;
    private:
        juce::String title;
        juce::Colour accent = theme::sage;
        bool showScale = true;
        float displayDb[2] { minDb, minDb }, holdDb[2] { minDb, minDb }, holdTime[2] { 0, 0 };
        float xFor (float db, juce::Rectangle<float> bar) const;
    };
}
