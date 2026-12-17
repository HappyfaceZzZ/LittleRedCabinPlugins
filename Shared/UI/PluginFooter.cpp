#include "PluginFooter.h"
#include "../Parameters/CommonParameters.h"

namespace lrc::ui
{
    PluginFooter::PluginFooter (const EffectUiContext& c, const std::string& outputParamId, const std::string& autoGainParamId,
                                juce::Colour accent, Model m)
        : ctx (c), outputId (outputParamId), model (std::move (m)),
          output (c, outputParamId, accent),
          autoGain (c, autoGainParamId, accent)
    {
        inMeter.setTitle ("IN");
        outMeter.setTitle ("OUT");
        inMeter.setAccent (accent);
        outMeter.setAccent (accent);
        autoGain.setOnDark (true);
        addAndMakeVisible (inMeter);
        addAndMakeVisible (outMeter);
        addAndMakeVisible (output);
        addAndMakeVisible (autoGain);
        addAndMakeVisible (advanced);
        advanced.setClickingTogglesState (true);
        advanced.setOnDark (true, accent);
        advanced.setTooltip ("Show the advanced controls");
        advanced.onClick = [this] { if (model.setAdvancedOpen) model.setAdvancedOpen (advanced.getToggleState()); };
        advanced.setToggleState (model.advancedOpen && model.advancedOpen(), juce::dontSendNotification);

        // DELTA: hear only what the effect does (a listening aid bound to the shared parameter)
        if (auto* p = c.getParameter (params::common::ids::delta))
        {
            addAndMakeVisible (delta);
            delta.setOnDark (true, theme::terracotta);
            delta.setTooltip (c.def (params::common::ids::delta).description);
            deltaAttachment = std::make_unique<juce::ParameterAttachment> (*p,
                [this] (float v) { delta.setToggleState (v >= 0.5f, juce::dontSendNotification); }, c.undoManager);
            delta.onClick = [this] { deltaAttachment->setValueAsCompleteGesture (delta.getToggleState() ? 0.0f : 1.0f); };
            deltaAttachment->sendInitialUpdate();
        }
        startTimerHz (30);
    }

    PluginFooter::~PluginFooter() { stopTimer(); }

    void PluginFooter::updateMeters (float seconds)
    {
        if (model.takeInputPeak)  inMeter.pushPeaks (model.takeInputPeak (0), model.takeInputPeak (1), seconds);
        if (model.takeOutputPeak) outMeter.pushPeaks (model.takeOutputPeak (0), model.takeOutputPeak (1), seconds);
        if (model.advancedOpen) advanced.setToggleState (model.advancedOpen(), juce::dontSendNotification);
        repaint (outputValue);
        juce::String tip ("Auto gain keeps the output as loud as the input");
        if (model.autoGainDb && autoGain.isOn())
            tip << " (now " << juce::String (model.autoGainDb(), 1) << " dB)";
        if (tip != autoGain.getTooltip()) autoGain.setTooltip (tip);
    }

    void PluginFooter::resized()
    {
        auto r = getLocalBounds().reduced (24, 10);
        dividers.clear();
        const int meterW = (int) ((float) r.getWidth() * (delta.isVisible() ? 0.185f : 0.215f));
        inMeter.setBounds (r.removeFromLeft (meterW));
        r.removeFromLeft (16); dividers.push_back (r.getX()); r.removeFromLeft (16);

        // Right block: | ADVANCED  BYPASS (o)
        const int deltaW = delta.isVisible() ? 64 + 8 : 0;
        auto right = r.removeFromRight (16 + 1 + 16 + deltaW + 100 + 16 + 82 + 40);
        auto outArea = r.removeFromRight (meterW);
        r.removeFromRight (16); dividers.push_back (r.getRight()); r.removeFromRight (16);

        outputLabel = r.removeFromLeft (60);
        outputValue = r.removeFromRight (52);
        output.setBounds (r.reduced (4, 0).withSizeKeepingCentre (r.getWidth() - 8, 22));

        outMeter.setBounds (outArea);

        right.removeFromLeft (16); dividers.push_back (right.getX()); right.removeFromLeft (17);
        if (deltaW > 0) { delta.setBounds (right.removeFromLeft (64).withSizeKeepingCentre (64, 28)); right.removeFromLeft (8); }
        advanced.setBounds (right.removeFromLeft (100).withSizeKeepingCentre (100, 28));
        right.removeFromLeft (16);
        autoGainLabel = right.removeFromLeft (82);
        autoGain.setBounds (right.withSizeKeepingCentre (40, 22));
    }

    void PluginFooter::paint (juce::Graphics& g)
    {
        g.fillAll (theme::espresso);
        g.setColour (theme::displayLine);
        for (int x : dividers) g.fillRect ((float) x, 14.0f, 1.0f, (float) getHeight() - 28.0f);

        g.setColour (theme::textOnDark);
        g.setFont (theme::caps (11.5f, 0.16f));
        g.drawText ("OUTPUT", outputLabel, juce::Justification::centredLeft, false);
        g.drawText ("AUTO GAIN", autoGainLabel, juce::Justification::centredLeft, false);
        g.setFont (theme::mono (12.0f));
        g.setColour (theme::textOnDarkDim);
        g.drawText (output.getValueText(), outputValue, juce::Justification::centredRight, false);
    }
}
