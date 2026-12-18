#pragma once

// Factory presets for the Saturator (Brasa). Pure data (plain parameter values by id),
// so the same table serves the standalone plugin and a future FLORA module browser.
// Parameters a preset does not list keep their defaults.
//
// These are design targets written from the DSP behaviour; they have not been
// through listening tests yet.

#include "SaturatorParameters.h"
#include "../../Shared/Presets/FactoryPreset.h"

namespace lrc::saturator
{
    using presets::FactoryPreset;

    inline const std::vector<FactoryPreset>& factoryPresets()
    {
        constexpr float tape = 0.0f, tube = 1.0f, iron = 2.0f, clip = 3.0f, phone = 4.0f, saw = 5.0f;
        static const std::vector<FactoryPreset> presets {
            { "Warm Glow", "Mix", "A little tube warmth on anything. The default place to start.",
              { { ids::type, tube }, { ids::drive, 30.0f }, { ids::mix, 100.0f } } },
            { "Tape Bus", "Mix", "Soft tape glue for the mix bus: rounder top, a touch of low end.",
              { { ids::type, tape }, { ids::drive, 25.0f }, { ids::tone, -10.0f }, { ids::dynamics, 20.0f }, { ids::mix, 100.0f } } },
            { "Console Iron", "Mix", "Transformer weight on the low end, the top left alone.",
              { { ids::type, iron }, { ids::drive, 35.0f }, { ids::dynamics, 15.0f }, { ids::mix, 100.0f } } },
            { "Vocal Velvet", "Vocals", "Tube colour that keeps the consonants: dynamics restored, fizz rolled off.",
              { { ids::type, tube }, { ids::drive, 45.0f }, { ids::tone, -15.0f }, { ids::dynamics, 50.0f }, { ids::mix, 70.0f },
                { ids::lowCut, 90.0f }, { ids::highCut, 14000.0f } } },
            { "Vocal Grit", "Vocals", "Parallel clipping that brings a vocal forward in a busy mix.",
              { { ids::type, clip }, { ids::drive, 60.0f }, { ids::tone, 15.0f }, { ids::dynamics, 30.0f }, { ids::mix, 35.0f },
                { ids::lowCut, 200.0f } } },
            { "Drum Crunch", "Drums", "Parallel tape crunch with the transients put back.",
              { { ids::type, tape }, { ids::drive, 70.0f }, { ids::dynamics, 60.0f }, { ids::mix, 45.0f } } },
            { "Snare Smack", "Drums", "Hard clipping that holds back the peaks and fattens the body.",
              { { ids::type, clip }, { ids::drive, 55.0f }, { ids::tone, 10.0f }, { ids::mix, 100.0f } } },
            { "Room Squash", "Drums", "Squashed, breathing room mics, blended under the kit.",
              { { ids::type, tube }, { ids::drive, 75.0f }, { ids::dynamics, -70.0f }, { ids::tone, 10.0f }, { ids::mix, 40.0f } } },
            { "Bass Weight", "Bass", "Iron on the bass: the low end saturates first and grows.",
              { { ids::type, iron }, { ids::drive, 55.0f }, { ids::tone, -10.0f }, { ids::mix, 100.0f } } },
            { "Bass Bite", "Bass", "Grit only above the lows, so the bottom stays clean.",
              { { ids::type, clip }, { ids::drive, 65.0f }, { ids::tone, 20.0f }, { ids::mix, 50.0f }, { ids::lowCut, 250.0f } } },
            { "Amp Edge", "Guitar", "Tube push on the edge of breaking up.",
              { { ids::type, tube }, { ids::drive, 60.0f }, { ids::bias, 30.0f }, { ids::tone, 5.0f }, { ids::mix, 100.0f },
                { ids::lowCut, 80.0f } } },
            { "Chainsaw", "Guitar", "Swedish chainsaw fuzz: everything on full.",
              { { ids::type, saw }, { ids::drive, 80.0f }, { ids::mix, 100.0f }, { ids::lowCut, 60.0f } } },
            { "Saw Blend", "Synth", "The chainsaw tucked under a synth for bite and teeth.",
              { { ids::type, saw }, { ids::drive, 55.0f }, { ids::tone, -10.0f }, { ids::mix, 30.0f } } },
            { "Electric Piano Tube", "Keys", "Gentle bark on electric piano and organ.",
              { { ids::type, tube }, { ids::drive, 50.0f }, { ids::bias, 20.0f }, { ids::tone, -5.0f }, { ids::dynamics, 25.0f },
                { ids::mix, 100.0f } } },
            { "Kitchen Phone", "Lo-fi", "A voice down the line from a 1960s desk phone.",
              { { ids::type, phone }, { ids::drive, 45.0f }, { ids::mix, 100.0f } } },
            { "Phone Blend", "Lo-fi", "The phone under the dry signal: presence and grit, still full.",
              { { ids::type, phone }, { ids::drive, 60.0f }, { ids::tone, 10.0f }, { ids::mix, 30.0f } } },
            { "Worn Cassette", "Lo-fi", "A tired tape: dark, soft and a little squashed.",
              { { ids::type, tape }, { ids::drive, 65.0f }, { ids::tone, -45.0f }, { ids::dynamics, -30.0f }, { ids::mix, 100.0f },
                { ids::highCut, 7000.0f } } },
            { "Embers", "Creative", "Everything burning: fuzz, dark and squashed into a wall.",
              { { ids::type, saw }, { ids::drive, 100.0f }, { ids::tone, -40.0f }, { ids::dynamics, -50.0f }, { ids::mix, 100.0f },
                { ids::highCut, 6000.0f }, { ids::output, -2.0f } } },
        };
        return presets;
    }
}
