#pragma once

// The Randomize control in the plugin header: one compact key in two parts.
//
//   [ dice | SUBTLE v ]
//
// The mustard dice randomizes (and rolls to a new face each time); the profile name
// opens a menu of sound characters, each with its description and a leaf in its own
// colour, plus the randomize intensity. Everything goes through Model, so the control
// knows nothing about a specific effect.

#include "Controls.h"

namespace lrc::ui
{
    class RandomizeControl : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        struct Model
        {
            std::function<juce::StringArray()> profileNames, profileDescriptions;
            std::function<int()> profileIndex;
            std::function<void (int)> setProfile;
            std::function<float()> intensity;          // 0..1
            std::function<void (float)> setIntensity;
            std::function<void()> randomize;
        };

        explicit RandomizeControl (Model model);
        ~RandomizeControl() override;

        // Natural width for the current profile name
        int getPreferredWidth() const;
        void refresh();

        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        bool keyPressed (const juce::KeyPress&) override;

        void roll();          // randomize + dice animation
        void showMenu();

        // The menu's rows laid out on its espresso background, the first character
        // highlighted (screenshots and documentation; the real menu is a PopupMenu).
        static std::unique_ptr<juce::Component> createMenuPreview (const Model& model);

    private:
        enum class Part { none, dice, profile };
        Part partAt (juce::Point<int>) const;
        juce::Rectangle<float> diceArea() const;
        void timerCallback() override;
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;

        Model model;
        juce::String profileName;
        Part hover = Part::none, pressed = Part::none;
        int face = 5;                 // dice face shown (1..6)
        float rollProgress = 1.0f;    // 0..1 while the dice turns
        juce::Random rng;
    };
}
