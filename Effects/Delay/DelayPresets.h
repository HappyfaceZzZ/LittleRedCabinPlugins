#pragma once

// Factory presets for Delay. Pure data (plain parameter values by id), so the same
// table serves the standalone plugin and a future FLORA module browser.
// Parameters a preset does not list keep their defaults.
//
// These are design targets written from the DSP behaviour; they have not been
// through listening tests yet.

#include "DelayParameters.h"
#include "../../Shared/Presets/FactoryPreset.h"

namespace lrc::delay
{
    using presets::FactoryPreset;

    inline const std::vector<FactoryPreset>& factoryPresets()
    {
        constexpr float tape = 0.0f, digital = 1.0f, diffuse = 2.0f;
        static const std::vector<FactoryPreset> presets {
            { "Warm Slapback", "Vocals", "Short tape slap for vocals and rockabilly guitar.",
              { { ids::algorithm, tape }, { ids::time, 110.0f }, { ids::feedback, 10.0f }, { ids::tone, -15.0f }, { ids::mod, 20.0f },
                { ids::width, 30.0f }, { ids::mix, 22.0f }, { ids::lowCut, 120.0f }, { ids::highCut, 7000.0f }, { ids::drive, 25.0f } } },
            { "Dotted Eighth", "Guitar", "The classic dotted-eighth rhythm delay, synced to the host.",
              { { ids::algorithm, digital }, { ids::sync, 1.0f }, { ids::division, 7.0f }, { ids::feedback, 38.0f }, { ids::tone, -10.0f },
                { ids::mod, 10.0f }, { ids::width, 60.0f }, { ids::mix, 28.0f }, { ids::lowCut, 150.0f }, { ids::highCut, 9000.0f } } },
            { "Clean Quarter", "Vocals", "Exact quarter-note repeats that duck under the vocal.",
              { { ids::algorithm, digital }, { ids::sync, 1.0f }, { ids::division, 8.0f }, { ids::feedback, 25.0f }, { ids::mod, 0.0f },
                { ids::mix, 20.0f }, { ids::lowCut, 200.0f }, { ids::highCut, 10000.0f }, { ids::duck, 40.0f }, { ids::drive, 0.0f } } },
            { "Vocal Throw", "Vocals", "Darker synced throws that only bloom in the gaps.",
              { { ids::algorithm, digital }, { ids::sync, 1.0f }, { ids::division, 8.0f }, { ids::feedback, 40.0f }, { ids::tone, -15.0f },
                { ids::mix, 35.0f }, { ids::lowCut, 250.0f }, { ids::highCut, 8000.0f }, { ids::duck, 70.0f }, { ids::duckRelease, 300.0f } } },
            { "Tight Doubler", "Vocals", "A short offset double for width without obvious echoes.",
              { { ids::algorithm, digital }, { ids::time, 28.0f }, { ids::offset, 12.0f }, { ids::feedback, 0.0f }, { ids::mod, 35.0f },
                { ids::width, 50.0f }, { ids::mix, 30.0f }, { ids::lowCut, 150.0f }, { ids::drive, 0.0f } } },
            { "Cassette Memory", "Lo-fi", "Wobbly, saturated tape repeats that fade into the past.",
              { { ids::algorithm, tape }, { ids::time, 420.0f }, { ids::feedback, 55.0f }, { ids::tone, -40.0f }, { ids::mod, 65.0f },
                { ids::width, 45.0f }, { ids::mix, 35.0f }, { ids::lowCut, 90.0f }, { ids::highCut, 5500.0f }, { ids::drive, 55.0f },
                { ids::output, -1.0f } } },
            { "Old Radio", "Lo-fi", "Narrow, band-limited and driven: a delay from the kitchen radio.",
              { { ids::algorithm, tape }, { ids::time, 240.0f }, { ids::feedback, 45.0f }, { ids::tone, -60.0f }, { ids::mod, 40.0f },
                { ids::width, 0.0f }, { ids::mix, 35.0f }, { ids::lowCut, 500.0f }, { ids::highCut, 3500.0f }, { ids::drive, 80.0f },
                { ids::output, -2.0f } } },
            { "Space Echo Dub", "Creative", "Long dub feedback with a darkening, saturated loop. Ride the Time knob.",
              { { ids::algorithm, tape }, { ids::time, 380.0f }, { ids::feedback, 78.0f }, { ids::tone, -25.0f }, { ids::mod, 45.0f },
                { ids::width, 60.0f }, { ids::mix, 40.0f }, { ids::lowCut, 200.0f }, { ids::drive, 60.0f }, { ids::output, -2.0f } } },
            { "Ping Pong Garden", "Synth", "Eighth notes bouncing between left and right.",
              { { ids::algorithm, digital }, { ids::sync, 1.0f }, { ids::division, 5.0f }, { ids::feedback, 45.0f }, { ids::tone, -10.0f },
                { ids::mod, 15.0f }, { ids::width, 100.0f }, { ids::mix, 30.0f } } },
            { "Rhythmic Triplets", "Guitar", "Eighth-note triplets, wide and tucked behind the part.",
              { { ids::algorithm, digital }, { ids::sync, 1.0f }, { ids::division, 3.0f }, { ids::feedback, 35.0f }, { ids::width, 85.0f },
                { ids::mix, 25.0f }, { ids::lowCut, 200.0f }, { ids::highCut, 8000.0f } } },
            { "Wide Keys", "Keys", "Warm tape repeats with a left/right offset for piano and Rhodes.",
              { { ids::algorithm, tape }, { ids::time, 300.0f }, { ids::offset, 18.0f }, { ids::feedback, 30.0f }, { ids::tone, -20.0f },
                { ids::mod, 30.0f }, { ids::width, 50.0f }, { ids::mix, 25.0f } } },
            { "Drum Room Slap", "Drums", "A short diffused slap that puts drums in a small room.",
              { { ids::algorithm, diffuse }, { ids::time, 70.0f }, { ids::feedback, 20.0f }, { ids::diffusion, 70.0f }, { ids::width, 80.0f },
                { ids::mix, 18.0f }, { ids::lowCut, 300.0f } } },
            { "Bass Slap", "Bass", "A tight repeat that leaves the low end alone.",
              { { ids::algorithm, digital }, { ids::time, 140.0f }, { ids::feedback, 15.0f }, { ids::lowCut, 400.0f }, { ids::mix, 20.0f },
                { ids::width, 30.0f } } },
            { "Nordic Hall", "Ambient", "Repeats that turn into a hall after a few bounces.",
              { { ids::algorithm, diffuse }, { ids::time, 480.0f }, { ids::feedback, 70.0f }, { ids::diffusion, 80.0f }, { ids::mod, 40.0f },
                { ids::tone, -20.0f }, { ids::width, 70.0f }, { ids::mix, 35.0f }, { ids::lowCut, 180.0f } } },
            { "Fog Bank", "Ambient", "Very long, dense and dark: a wash behind sustained parts.",
              { { ids::algorithm, diffuse }, { ids::time, 900.0f }, { ids::feedback, 82.0f }, { ids::diffusion, 100.0f }, { ids::mod, 55.0f },
                { ids::tone, -35.0f }, { ids::width, 85.0f }, { ids::mix, 45.0f }, { ids::output, -1.5f } } },
            { "Shimmer Wash", "Pads", "Bright, airy diffusion for pads and clean guitar.",
              { { ids::algorithm, diffuse }, { ids::time, 650.0f }, { ids::feedback, 75.0f }, { ids::diffusion, 90.0f }, { ids::tone, 30.0f },
                { ids::mod, 60.0f }, { ids::width, 90.0f }, { ids::mix, 40.0f }, { ids::lowCut, 400.0f } } },
            { "Long Goodbye", "Ambient", "Slow tape repeats over a second apart, ducked while you play.",
              { { ids::algorithm, tape }, { ids::time, 1200.0f }, { ids::feedback, 65.0f }, { ids::tone, -30.0f }, { ids::mod, 25.0f },
                { ids::width, 75.0f }, { ids::mix, 30.0f }, { ids::duck, 30.0f } } },

            // 1.1: Lo-Fi, Shift and M/S
            { "Shimmer Climb", "Ambient", "Every repeat an octave higher, diffused into a bright halo above the source.",
              { { ids::algorithm, diffuse }, { ids::time, 520.0f }, { ids::feedback, 62.0f }, { ids::shift, 12.0f }, { ids::diffusion, 85.0f },
                { ids::tone, 5.0f }, { ids::mod, 35.0f }, { ids::width, 85.0f }, { ids::mix, 32.0f }, { ids::lowCut, 300.0f },
                { ids::highCut, 12000.0f }, { ids::duck, 25.0f } } },
            { "Falling Fifths", "Creative", "Synced repeats that fall a fifth each time, into the dark.",
              { { ids::algorithm, digital }, { ids::sync, 1.0f }, { ids::division, 8.0f }, { ids::feedback, 55.0f }, { ids::shift, -7.0f },
                { ids::tone, -20.0f }, { ids::width, 60.0f }, { ids::mix, 30.0f }, { ids::lowCut, 90.0f } } },
            { "Crushed Tape", "Lo-fi", "Tape echo through a sampler from the eighties: grit that grows with every pass.",
              { { ids::algorithm, tape }, { ids::time, 340.0f }, { ids::feedback, 50.0f }, { ids::lofi, 55.0f }, { ids::tone, -20.0f },
                { ids::mod, 45.0f }, { ids::width, 40.0f }, { ids::mix, 30.0f }, { ids::lowCut, 150.0f }, { ids::drive, 35.0f } } },
            { "Side Echo", "Mixing", "Eighth notes only on the sides: bass, kick and lead vocal in the centre stay dry.",
              { { ids::algorithm, digital }, { ids::sync, 1.0f }, { ids::division, 5.0f }, { ids::feedback, 35.0f }, { ids::msMode, 2.0f },
                { ids::width, 100.0f }, { ids::mix, 35.0f }, { ids::lowCut, 200.0f }, { ids::highCut, 9000.0f } } },
        };
        return presets;
    }
}
