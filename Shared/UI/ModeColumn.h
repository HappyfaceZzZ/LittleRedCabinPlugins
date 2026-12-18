#pragma once

// The left column of an effect editor: the effect's name, a big picture of the selected
// mode (algorithm / type) and small pictures of every mode to pick from. People choose
// by picture and by ear; the mode's name shows under the big picture, and on the small
// ones as a tooltip. The column is bound to one choice parameter, so the host still sees
// the choices as words (automation, screen readers).
//
//   +------------------+
//   | KRUSNING  [on]   |   title (+ optional back button) and the editor's switch
//   |   [  picture  ]  |   breathes with the sound (`activity`), cross-fades on change
//   |   CLASSIC   [L]  |   name, then the editor's lock in getLockArea()
//   |   one-line blurb |
//   |   [extra area ]  |   free for the editor (Dimension buttons, Freeze, ...)
//   | [o]  [o]  [o]    |   one key per mode (two rows of smaller keys for more than
//   |                  |   four modes; the picture shrinks to make room)
//   +------------------+
//
// The editor owns the switch, lock and extras and lays them over the areas it gets here.

#include "Controls.h"
#include "EffectUiContext.h"

namespace lrc::ui
{
    class ModeColumn : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
    {
    public:
        // Draws a mode's picture fitted into a square `r`; tide (-1..1) and swell (0..1)
        // let it breathe with the sound (both 0 for the small keys).
        using Picture = std::function<void (juce::Graphics&, juce::Rectangle<float> r, float tide, float swell)>;
        struct Mode
        {
            juce::String blurb;   // one short line under the name
            Picture picture;
        };

        static constexpr int preferredWidth = 236;

        // A picture drawn from SVG artwork in a 200 x 200 viewBox (parsed once). It sways
        // and swells a little with the sound.
        static Picture svgPicture (const void* svgData, size_t svgSize);

        ModeColumn (const EffectUiContext& ctx, const std::string& paramId, juce::String title, juce::Colour accent,
                    std::vector<Mode> modes, std::function<float()> activity);
        ~ModeColumn() override;

        int getSelectedIndex() const noexcept { return selected; }
        int getNumModes() const noexcept { return (int) modes.size(); }
        void select (int index);
        void setHasBack (bool b) { hasBack = b; resized(); repaint(); }

        // Areas in this component's coordinates for the editor's own controls
        juce::Rectangle<int> getBackArea() const noexcept    { return backArea; }
        juce::Rectangle<int> getSwitchArea() const noexcept  { return switchArea; }
        juce::Rectangle<int> getLockArea() const noexcept    { return lockArea; }
        juce::Rectangle<int> getExtraArea() const noexcept   { return extraArea; }
        juce::Rectangle<float> getPictureArea() const noexcept { return pictureArea; }
        juce::Button& getKey (int index) { return *keys[(size_t) index]; }   // tests

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        struct Key : public juce::Button
        {
            Key (ModeColumn& o, int i, const juce::String& name);
            void paintButton (juce::Graphics&, bool highlighted, bool down) override;
            ModeColumn& owner;
            const int index;
        };

        void timerCallback() override;
        void setSelectedFromHost (int index);

        juce::ParameterAttachment attachment;
        const juce::String title;
        const juce::Colour accent;
        std::vector<Mode> modes;
        juce::StringArray names;
        std::vector<std::unique_ptr<Key>> keys;
        std::function<float()> activity;

        int selected = 0, previous = -1;
        float fade = 1.0f;                     // cross-fade from `previous` to `selected`
        float phase = 0.0f, swell = 0.0f;      // breathing, as MotifEmblem
        bool hasBack = false;

        juce::Rectangle<int> titleArea, backArea, switchArea, lockArea, extraArea, nameArea, blurbArea;
        juce::Rectangle<float> pictureArea;
    };
}
