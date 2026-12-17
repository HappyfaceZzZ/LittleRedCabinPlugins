#pragma once

// The Dimension unit's four buttons, laid over the selected DIMENSION key: small
// latching keys 1-4 bound to dim1..dim4. Any combination may be in, as on the unit
// (pressing one never releases another).

#include "ChorusParameters.h"
#include "../../Shared/UI/Theme.h"
#include "../../Shared/UI/EffectUiContext.h"

namespace lrc::chorus
{
    class DimensionButtons : public juce::Component
    {
    public:
        static constexpr int keySize = 20, keyGap = 4;
        static constexpr int preferredWidth = 4 * keySize + 3 * keyGap;

        explicit DimensionButtons (const ui::EffectUiContext& ctx)
        {
            for (int k = 0; k < 4; ++k)
            {
                keys[(size_t) k] = std::make_unique<Key> (ctx, ids::dimButtons[k], k + 1);
                addAndMakeVisible (*keys[(size_t) k]);
            }
            setTitle ("Dimension buttons");
        }

        void resized() override
        {
            auto r = getLocalBounds().withSizeKeepingCentre (preferredWidth, keySize);
            for (auto& k : keys)
            {
                k->setBounds (r.removeFromLeft (keySize));
                r.removeFromLeft (keyGap);
            }
        }

        juce::Button& getKey (int index) { return *keys[(size_t) index]; }

    private:
        class Key : public juce::Button
        {
        public:
            Key (const ui::EffectUiContext& ctx, const char* id, int number)
                : juce::Button ("Dimension " + juce::String (number)),
                  attachment (ctx.param (id), [this] (float v) { setToggleState (v >= 0.5f, juce::dontSendNotification); }, ctx.undoManager)
            {
                setButtonText (juce::String (number));
                setTooltip ("Dimension button " + juce::String (number) + ". Buttons combine; with any button in, "
                            "Rate, Depth, Delay, Feedback and Spread follow the unit.");
                setClickingTogglesState (false);
                onClick = [this] { attachment.setValueAsCompleteGesture (getToggleState() ? 0.0f : 1.0f); };
                attachment.sendInitialUpdate();
            }

            void paintButton (juce::Graphics& g, bool over, bool down) override
            {
                using namespace ui::theme;
                auto r = getLocalBounds().toFloat().reduced (0.5f);
                const bool on = getToggleState();
                // On the espresso key: sage when in, a faint ivory outline when out
                auto fill = on ? sage : textOnDark.withAlpha (over ? 0.16f : 0.06f);
                if (down) fill = fill.darker (0.2f);
                g.setColour (fill);
                g.fillRoundedRectangle (r, 4.0f);
                g.setColour (on ? sage.brighter (0.2f) : textOnDark.withAlpha (0.5f));
                g.drawRoundedRectangle (r, 4.0f, 1.0f);
                g.setColour (on ? espresso : textOnDark.withAlpha (0.85f));
                g.setFont (caps (11.0f, 0.0f));
                g.drawText (getButtonText(), r.translated (0.0f, down ? 0.5f : 0.0f), juce::Justification::centred, false);
            }

        private:
            juce::ParameterAttachment attachment;
        };

        std::array<std::unique_ptr<Key>, 4> keys;
    };
}
