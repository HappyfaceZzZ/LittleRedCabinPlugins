#pragma once

// Standalone window shared by every Little Red Cabin effect: shared header + the
// effect's editor body + shared footer. Laid out at a logical 1200 x 600 and scaled
// as a whole (vector drawing, so it stays sharp at any size and display scale).

#include "EffectAudioProcessor.h"
#include "../UI/EffectEditorBody.h"
#include "../UI/PluginHeader.h"
#include "../UI/PluginFooter.h"

namespace lrc::plugin
{
    class EffectPluginEditor : public juce::AudioProcessorEditor
    {
    public:
        static constexpr int logicalWidth = 1200, logicalHeight = 600, headerHeight = 64;

        // `body` is laid out below the header at its own logical height.
        EffectPluginEditor (EffectAudioProcessor&, juce::Colour accent, std::unique_ptr<ui::EffectEditorBody> body);
        ~EffectPluginEditor() override;

        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;

        ui::EffectEditorBody& getBody() { return *body; }
        ui::PluginFooter& getFooter() { return *footer; }
        ui::PluginHeader& getHeader() { return *header; }

        // The plugin's emblem in the header, next to the logo: it breathes with the sound
        // (more with more mix) while audio runs, and is still when bypassed or idle.
        void setEmblem (ui::motifs::MotifEmblem::Painter painter, const dsp::FrameVisualState& visuals)
        {
            header->setEmblem (std::move (painter), [&visuals, last = std::uint32_t (0), idle = 0] () mutable
            {
                const auto counter = visuals.blockCounter.load (std::memory_order_relaxed);
                idle = counter != last ? 0 : idle + 1;
                last = counter;
                if (idle > 10 || visuals.bypassed.load (std::memory_order_relaxed)) return 0.0f;
                return 0.35f + 0.65f * visuals.mix.load (std::memory_order_relaxed);
            });
        }

        // Optional backdrop behind the whole window, in logical 1200 x 600 coordinates. It
        // runs first in every paint pass (the header, body and footer paint over it), so an
        // effect that changes the palette for its window applies it here.
        using Backdrop = std::function<void (juce::Graphics&, juce::Rectangle<float>)>;
        void setBackdrop (Backdrop b) { backdrop = std::move (b); repaint(); }
        // Shows "Animation" in the settings menu (effects with moving decoration)
        void setHasAnimation (bool b) { hasAnimation = b; }
        // Repaints the whole window, every part of it (after a palette change)
        void repaintEverything();

    private:
        void showPresetMenu();
        void showSettingsMenu (juce::Component& anchor);
        void savePresetAs();

        EffectAudioProcessor& processor;
        // Shared by all open editors; it is also the default for popups and dialogs.
        juce::SharedResourcePointer<ui::theme::LookAndFeel> lookAndFeel;
        juce::Component content;
        std::unique_ptr<ui::PluginHeader> header;
        std::unique_ptr<ui::EffectEditorBody> body;
        std::unique_ptr<ui::PluginFooter> footer;
        juce::TooltipWindow tooltips { this, 700 };
        std::unique_ptr<juce::AlertWindow> saveDialog;
        bool sizeRestored = false, hasAnimation = false;
        Backdrop backdrop;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectPluginEditor)
    };
}
