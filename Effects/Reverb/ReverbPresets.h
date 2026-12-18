#pragma once

// Factory presets for the Reverb (Norrsken). Pure data (plain parameter values by id),
// so the same table serves the standalone plugin and a future FLORA module browser.
// Parameters a preset does not list keep their defaults. Freeze is a performance
// switch and never part of a preset.
//
// These are design targets written from the DSP behaviour; they have not been
// through listening tests yet.

#include "ReverbParameters.h"
#include "../../Shared/Presets/FactoryPreset.h"

namespace lrc::reverb
{
    using presets::FactoryPreset;

    inline const std::vector<FactoryPreset>& factoryPresets()
    {
        constexpr float shimmer = 0.0f, bloom = 1.0f, cloud = 2.0f, chorale = 3.0f, swell = 4.0f, echo = 5.0f;
        static const std::vector<FactoryPreset> presets {
            { "Northern Lights", "Ambient", "The tail climbs in octaves and glitters. The default place to start.",
              { { ids::mode, shimmer }, { ids::decay, 6.0f }, { ids::size, 70.0f }, { ids::glow, 55.0f }, { ids::air, 40.0f },
                { ids::mix, 35.0f } } },
            { "Glass Cathedral", "Ambient", "A vast, bright space where every note rises to the roof.",
              { { ids::mode, shimmer }, { ids::decay, 12.0f }, { ids::size, 90.0f }, { ids::glow, 80.0f }, { ids::air, 60.0f },
                { ids::mix, 40.0f }, { ids::preDelay, 40.0f } } },
            { "Soft Halo", "Vocals", "A gentle shimmer around a voice, the words left clear.",
              { { ids::mode, shimmer }, { ids::decay, 3.5f }, { ids::size, 50.0f }, { ids::glow, 30.0f }, { ids::air, 20.0f },
                { ids::mix, 25.0f }, { ids::preDelay, 50.0f }, { ids::duck, 35.0f } } },
            { "Slow Bloom", "Ambient", "The reverb opens slowly after each note, like a flower.",
              { { ids::mode, bloom }, { ids::decay, 7.0f }, { ids::size, 75.0f }, { ids::glow, 65.0f }, { ids::air, 10.0f },
                { ids::mix, 40.0f } } },
            { "Dawn", "Pads", "A long, warm bloom that rises under a held chord.",
              { { ids::mode, bloom }, { ids::decay, 10.0f }, { ids::size, 85.0f }, { ids::glow, 85.0f }, { ids::air, -10.0f },
                { ids::mix, 45.0f } } },
            { "Vocal Bloom", "Vocals", "Space that grows in the gaps between phrases.",
              { { ids::mode, bloom }, { ids::decay, 3.0f }, { ids::size, 55.0f }, { ids::glow, 35.0f }, { ids::air, 25.0f },
                { ids::mix, 25.0f }, { ids::preDelay, 60.0f }, { ids::duck, 40.0f } } },
            { "Endless Haze", "Ambient", "A soft cloud that never quite ends.",
              { { ids::mode, cloud }, { ids::decay, 20.0f }, { ids::size, 100.0f }, { ids::glow, 80.0f }, { ids::air, -20.0f },
                { ids::mix, 50.0f } } },
            { "Snowfall", "Keys", "A light, airy haze for piano and keys.",
              { { ids::mode, cloud }, { ids::decay, 8.0f }, { ids::size, 80.0f }, { ids::glow, 50.0f }, { ids::air, 30.0f },
                { ids::mix, 35.0f } } },
            { "Pad Wash", "Pads", "Turns any sound into a wide, washed-out pad.",
              { { ids::mode, cloud }, { ids::decay, 12.0f }, { ids::size, 90.0f }, { ids::glow, 65.0f }, { ids::air, 0.0f },
                { ids::mix, 60.0f }, { ids::lowCut, 200.0f } } },
            { "Distant Choir", "Ambient", "A faint choir singing oo and oh somewhere in the room.",
              { { ids::mode, chorale }, { ids::decay, 7.0f }, { ids::size, 80.0f }, { ids::glow, 45.0f }, { ids::air, 0.0f },
                { ids::mix, 40.0f } } },
            { "Open Vowels", "Pads", "The choir opens up to ah: warm, human and wide.",
              { { ids::mode, chorale }, { ids::decay, 9.0f }, { ids::size, 85.0f }, { ids::glow, 90.0f }, { ids::air, 10.0f },
                { ids::mix, 45.0f } } },
            { "Volume Swell", "Guitar", "Notes fade in without their attack, with a soft room around them.",
              { { ids::mode, swell }, { ids::decay, 4.0f }, { ids::size, 60.0f }, { ids::glow, 35.0f }, { ids::air, 20.0f },
                { ids::mix, 100.0f } } },
            { "Bowed Strings", "Guitar", "Slow swells that turn plucked strings into bowed ones.",
              { { ids::mode, swell }, { ids::decay, 6.0f }, { ids::size, 70.0f }, { ids::glow, 55.0f }, { ids::air, 10.0f },
                { ids::mix, 100.0f } } },
            { "Tide", "Pads", "Long swells rising out of a dark sea.",
              { { ids::mode, swell }, { ids::decay, 10.0f }, { ids::size, 90.0f }, { ids::glow, 85.0f }, { ids::air, -10.0f },
                { ids::mix, 100.0f } } },
            { "Tape Space", "Guitar", "Warm tape echoes melting into a room.",
              { { ids::mode, echo }, { ids::decay, 4.0f }, { ids::size, 45.0f }, { ids::glow, 45.0f }, { ids::air, -20.0f },
                { ids::mix, 35.0f } } },
            { "Echo Galaxy", "Ambient", "Repeats that drift apart and dissolve into the stars.",
              { { ids::mode, echo }, { ids::decay, 9.0f }, { ids::size, 70.0f }, { ids::glow, 75.0f }, { ids::air, -10.0f },
                { ids::mix, 45.0f }, { ids::duck, 30.0f } } },
            { "Ambient Lead", "Guitar", "Echoes and space that step aside while you play.",
              { { ids::mode, echo }, { ids::decay, 5.0f }, { ids::size, 55.0f }, { ids::glow, 50.0f }, { ids::air, 15.0f },
                { ids::mix, 40.0f }, { ids::duck, 45.0f } } },
            { "Small Light", "Keys", "A short, bright shimmer that adds sparkle without a long tail.",
              { { ids::mode, shimmer }, { ids::decay, 1.8f }, { ids::size, 35.0f }, { ids::glow, 40.0f }, { ids::air, 50.0f },
                { ids::mix, 25.0f } } },
        };
        return presets;
    }
}
