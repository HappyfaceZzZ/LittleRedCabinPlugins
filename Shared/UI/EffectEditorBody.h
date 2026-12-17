#pragma once

// The expanded editor body of an effect (everything between the standalone header and
// footer, or inside FLORA's module wrapper). The host only needs to open and close the
// advanced section; everything else binds to parameters through EffectUiContext.

#include <juce_gui_basics/juce_gui_basics.h>

namespace lrc::ui
{
    class EffectEditorBody : public juce::Component
    {
    public:
        virtual void setAdvancedOpen (bool open) = 0;
        virtual bool isAdvancedOpen() const noexcept = 0;
    };
}
