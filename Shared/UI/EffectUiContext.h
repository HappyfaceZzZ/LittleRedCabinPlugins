#pragma once

// What an effect's UI needs from whoever hosts it (the standalone plugin today,
// FLORA later). Effect editors only talk to parameters through this, never to a
// specific AudioProcessor, so the same editor works in both places.

#include <juce_audio_processors/juce_audio_processors.h>
#include "../Randomization/ParameterLocks.h"
#include "../Parameters/ParameterRegistry.h"

namespace lrc::ui
{
    struct EffectUiContext
    {
        // Host parameter for a local id ("rate"); a FLORA host adds its instance prefix.
        std::function<juce::RangedAudioParameter* (const std::string& localId)> getParameter;
        const params::ParameterRegistry* registry = nullptr;
        juce::UndoManager* undoManager = nullptr;
        random::ParameterLocks* locks = nullptr;

        juce::RangedAudioParameter& param (const std::string& id) const
        {
            auto* p = getParameter (id);
            jassert (p != nullptr);
            return *p;
        }
        const params::ParameterDefinition& def (const std::string& id) const
        {
            const auto* d = registry->find (id);
            jassert (d != nullptr);
            return *d;
        }
        float value (const std::string& id) const
        {
            auto& p = param (id);
            return p.convertFrom0to1 (p.getValue());
        }
    };
}
