#pragma once

// Compact espresso footer of a standalone effect plugin:
//   IN [meters] | OUTPUT [slider] value | OUT [meters] | DELTA  ADVANCED | AUTO GAIN (switch)
// Bypass lives in each effect's title bar (its on/off switch) and in the host.

#include "Controls.h"
#include "LevelMeter.h"

namespace lrc::ui
{
    class PluginFooter : public juce::Component, private juce::Timer
    {
    public:
        struct Model
        {
            // Return the peak since the last call and reset it (linear, per channel).
            std::function<float (int channel)> takeInputPeak, takeOutputPeak;
            std::function<bool()> advancedOpen;
            std::function<void (bool)> setAdvancedOpen;
            // Current auto gain correction in dB (for the tooltip)
            std::function<float()> autoGainDb;
        };

        PluginFooter (const EffectUiContext& ctx, const std::string& outputParamId, const std::string& autoGainParamId,
                      juce::Colour accent, Model model);
        ~PluginFooter() override;

        void paint (juce::Graphics&) override;
        void resized() override;

        LevelMeter& getInputMeter()  { return inMeter; }
        LevelMeter& getOutputMeter() { return outMeter; }
        // One meter update step (also used by tests/screenshots without a timer)
        void updateMeters (float seconds);

    private:
        void timerCallback() override { updateMeters (1.0f / 30.0f); }

        const EffectUiContext& ctx;
        std::string outputId;
        Model model;
        LevelMeter inMeter, outMeter;
        HorizontalSlider output;
        ToggleSwitch autoGain;
        KeyButton advanced { "Advanced" }, delta { "Delta" };
        std::unique_ptr<juce::ParameterAttachment> deltaAttachment;
        juce::Rectangle<int> outputLabel, outputValue, autoGainLabel;
        std::vector<int> dividers;
    };
}
