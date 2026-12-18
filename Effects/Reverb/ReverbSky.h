#pragma once

// The Norrsken window's sky: the Aurora knob turns the whole window from day to night.
//
//   Aurora 0 - 50 %   daylight that slowly turns to dusk, with faint pastel curtains
//                     showing through the ivory.
//   Aurora 50 - 100 % night: the window falls dark (over about a second, so no text is
//                     ever left half-way between light and dark) and the northern lights
//                     grow brighter and taller the higher the knob goes.
//
// The curtains drift slowly and come alive while the tail sounds; frozen, they almost
// stand still and only shimmer. Stars twinkle in the night. The curtains are drawn into
// a small image (a quarter of the window's logical size: they are soft) once per frame,
// so the window's own paint stays cheap.

#include "../../Shared/UI/Theme.h"

namespace lrc::reverb
{
    class ReverbSky
    {
    public:
        ReverbSky();

        // The Aurora knob (0..1). Night starts above 54 % and ends below 46 % (so a knob
        // resting at the border does not flicker).
        void setAurora (float aurora01) noexcept;
        // Moves the sky on: dt in seconds, the tail's level (0..1), frozen or not. Without
        // motion the day/night change still happens, but at once and the curtains stand.
        void advance (double dt, float activity, bool frozen, bool motion);
        // Jumps to where the sky is heading (tests, screenshots, motion off)
        void settle() noexcept;

        float getAurora() const noexcept { return aurora; }
        float getNight() const noexcept { return night; }        // 0 = day .. 1 = night (animated)
        bool isNightTarget() const noexcept { return nightTarget; }
        double getTime() const noexcept { return time; }
        bool isChanging() const noexcept;                         // the palette is still moving

        // The palette the window paints in now
        ui::theme::Palette palette() const;
        // Fills the window's backdrop: the sky colour, the curtains and (unless told not
        // to) the stars
        void paint (juce::Graphics& g, juce::Rectangle<float> area, bool withStars = true);

        // How bright the curtains are now (0..1), for tests
        float curtainStrength() const noexcept;
        // The sky's own colour behind everything (opaque), for tests
        juce::Colour skyColour() const;

    private:
        void renderCurtains();

        float aurora = 0.5f;
        float night = 0.0f;   // linear 0..1; eased where it is used
        bool nightTarget = false, dirty = true, started = false, frozenNow = false;
        double time = 0.0, twinkle = 0.0;
        float liveliness = 0.0f;
        juce::Image curtains;
        struct Star { float x, y, size, rate, phase; bool sparkle; };
        std::vector<Star> stars;
    };
}
