#pragma once

// Factory presets for Krusning. Pure data (plain parameter values by id), so the same
// table serves the standalone plugin and a future FLORA module browser.
// Parameters a preset does not list keep their defaults.
//
// These are design targets written from the DSP behaviour; they have not been
// through listening tests yet.

#include "ChorusParameters.h"
#include "../../Shared/Presets/FactoryPreset.h"

namespace lrc::chorus
{
    using presets::FactoryPreset;

    inline const std::vector<FactoryPreset>& factoryPresets()
    {
        static const std::vector<FactoryPreset> presets {
            { "Soft Focus", "Vocals", "Gentle classic thickening that sits behind a lead vocal.",
              { { ids::algorithm, 0.0f }, { ids::rate, 0.78f }, { ids::depth, 42.0f }, { ids::delay, 14.0f }, { ids::feedback, 12.0f },
                { ids::spread, 85.0f }, { ids::mix, 35.0f }, { ids::highCut, 12000.0f }, { ids::drift, 25.0f }, { ids::color, 20.0f } } },
            { "Nordic Air", "Bus", "Dimension-style widening for mix buses and acoustic sources; mono-safe.",
              { { ids::algorithm, 2.0f }, { ids::rate, 0.32f }, { ids::depth, 35.0f }, { ids::delay, 11.0f }, { ids::feedback, 0.0f },
                { ids::spread, 95.0f }, { ids::mix, 40.0f }, { ids::lowCut, 120.0f }, { ids::highCut, 18000.0f }, { ids::color, 0.0f } } },
            { "Velvet Strings", "Pads", "Single-voice ensemble chorus, deep and dark, for string machines and pads.",
              { { ids::algorithm, 1.0f }, { ids::rate, 0.62f }, { ids::depth, 58.0f }, { ids::delay, 15.0f }, { ids::feedback, 0.0f },
                { ids::spread, 80.0f }, { ids::mix, 50.0f }, { ids::drift, 30.0f }, { ids::highCut, 11000.0f } } },
            { "Ensemble Pedal", "Classic", "The classic ensemble pedal: one bucket-brigade voice beside the direct sound, two pedals wide.",
              { { ids::algorithm, 1.0f }, { ids::rate, 1.85f }, { ids::depth, 50.0f }, { ids::delay, 14.0f }, { ids::feedback, 0.0f },
                { ids::spread, 100.0f }, { ids::mix, 100.0f }, { ids::drift, 10.0f }, { ids::lowCut, 20.0f }, { ids::highCut, 20000.0f },
                { ids::color, 0.0f } } },
            { "Dimension 1", "Classic", "Button 1 of the dimension unit: slow and very subtle, almost only width. Combine buttons in Dimension mode.",
              { { ids::algorithm, 2.0f }, { ids::rate, 0.27f }, { ids::depth, 73.0f }, { ids::delay, 7.7f }, { ids::feedback, 0.0f },
                { ids::spread, 85.0f }, { ids::mix, 50.0f }, { ids::lowCut, 20.0f }, { ids::highCut, 20000.0f }, { ids::color, 0.0f },
                { ids::dim1, 1.0f } } },
            { "Dimension 2", "Classic", "Button 2: the same slow sweep, deeper and shorter. Combine buttons in Dimension mode.",
              { { ids::algorithm, 2.0f }, { ids::rate, 0.27f }, { ids::depth, 94.0f }, { ids::delay, 5.1f }, { ids::feedback, 0.0f },
                { ids::spread, 89.0f }, { ids::mix, 50.0f }, { ids::lowCut, 20.0f }, { ids::highCut, 20000.0f }, { ids::color, 0.0f },
                { ids::dim2, 1.0f } } },
            { "Dimension 3", "Classic", "Button 3: twice the rate, clearly more movement, still mono-safe. Combine buttons in Dimension mode.",
              { { ids::algorithm, 2.0f }, { ids::rate, 0.56f }, { ids::depth, 68.0f }, { ids::delay, 5.1f }, { ids::feedback, 0.0f },
                { ids::spread, 88.0f }, { ids::mix, 50.0f }, { ids::lowCut, 20.0f }, { ids::highCut, 20000.0f }, { ids::color, 0.0f },
                { ids::dim3, 1.0f } } },
            { "Dimension 4", "Classic", "Button 4: the rate of button 3 with both voices strong, the most obvious movement. Combine buttons in Dimension mode.",
              { { ids::algorithm, 2.0f }, { ids::rate, 0.56f }, { ids::depth, 68.0f }, { ids::delay, 5.1f }, { ids::feedback, 0.0f },
                { ids::spread, 100.0f }, { ids::mix, 50.0f }, { ids::lowCut, 20.0f }, { ids::highCut, 20000.0f }, { ids::color, 0.0f },
                { ids::dim4, 1.0f } } },
            { "Sunday Morning", "Keys", "Warm, slow classic chorus for Rhodes and electric piano.",
              { { ids::algorithm, 0.0f }, { ids::rate, 0.55f }, { ids::depth, 48.0f }, { ids::delay, 16.0f }, { ids::feedback, 10.0f },
                { ids::spread, 80.0f }, { ids::mix, 40.0f }, { ids::highCut, 7500.0f }, { ids::drift, 30.0f }, { ids::color, 35.0f } } },
            { "Glass Garden", "Guitar", "Bright, shimmering chorus for clean electric guitar.",
              { { ids::algorithm, 0.0f }, { ids::rate, 1.15f }, { ids::depth, 38.0f }, { ids::delay, 8.0f }, { ids::feedback, 22.0f },
                { ids::spread, 90.0f }, { ids::mix, 42.0f }, { ids::highCut, 16000.0f }, { ids::drift, 15.0f }, { ids::color, 10.0f } } },
            { "Warm Cassette", "Lo-fi", "Darker, drifting classic chorus with analog colour.",
              { { ids::algorithm, 0.0f }, { ids::rate, 0.9f }, { ids::depth, 55.0f }, { ids::delay, 12.0f }, { ids::feedback, 18.0f },
                { ids::spread, 60.0f }, { ids::mix, 45.0f }, { ids::lowCut, 110.0f }, { ids::highCut, 5200.0f }, { ids::drift, 60.0f },
                { ids::color, 70.0f }, { ids::output, -1.0f } } },
            { "Floating Keys", "Keys", "Ensemble movement that lifts synth and piano chords.",
              { { ids::algorithm, 1.0f }, { ids::rate, 0.42f }, { ids::depth, 55.0f }, { ids::delay, 14.0f }, { ids::feedback, 0.0f },
                { ids::spread, 75.0f }, { ids::mix, 45.0f }, { ids::drift, 25.0f }, { ids::highCut, 13000.0f } } },
            { "Wide Awake", "Bus", "Strong dimension widening for synths and backing vocals.",
              { { ids::algorithm, 2.0f }, { ids::rate, 0.5f }, { ids::depth, 55.0f }, { ids::delay, 14.0f }, { ids::feedback, 4.0f },
                { ids::spread, 100.0f }, { ids::mix, 55.0f }, { ids::lowCut, 150.0f } } },
            { "Slow Bloom", "Pads", "Very slow, deep ensemble that slowly opens up sustained sounds.",
              { { ids::algorithm, 1.0f }, { ids::rate, 0.12f }, { ids::depth, 85.0f }, { ids::delay, 18.0f }, { ids::feedback, 15.0f },
                { ids::spread, 90.0f }, { ids::mix, 60.0f }, { ids::drift, 40.0f }, { ids::highCut, 9000.0f }, { ids::output, -0.5f } } },
            { "Midnight Ensemble", "Pads", "Dark, driven ensemble for backing vocals and strings.",
              { { ids::algorithm, 1.0f }, { ids::rate, 0.7f }, { ids::depth, 65.0f }, { ids::delay, 16.0f }, { ids::feedback, -10.0f },
                { ids::spread, 85.0f }, { ids::mix, 50.0f }, { ids::drift, 30.0f }, { ids::highCut, 6500.0f }, { ids::color, 50.0f } } },
            { "Gentle Motion", "Vocals", "Barely-there movement for vocals and acoustic guitar.",
              { { ids::algorithm, 0.0f }, { ids::rate, 0.35f }, { ids::depth, 25.0f }, { ids::delay, 10.0f }, { ids::feedback, 0.0f },
                { ids::spread, 70.0f }, { ids::mix, 22.0f }, { ids::drift, 20.0f }, { ids::highCut, 14000.0f }, { ids::color, 5.0f } } },
            { "Dream Guitar", "Guitar", "Long, deep and wide: shoegaze and ambient guitar.",
              { { ids::algorithm, 1.0f }, { ids::rate, 0.28f }, { ids::depth, 80.0f }, { ids::delay, 30.0f }, { ids::feedback, 30.0f },
                { ids::spread, 100.0f }, { ids::mix, 58.0f }, { ids::drift, 50.0f }, { ids::highCut, 8000.0f }, { ids::output, -1.0f } } },
            { "Silver Lake", "Bass", "Classic chorus for bass: centred low end, moving top.",
              { { ids::algorithm, 0.0f }, { ids::rate, 0.6f }, { ids::depth, 40.0f }, { ids::delay, 9.0f }, { ids::feedback, 5.0f },
                { ids::spread, 60.0f }, { ids::mix, 40.0f }, { ids::lowCut, 280.0f }, { ids::highCut, 9000.0f }, { ids::color, 25.0f } } },
            { "Subtle Dimension", "Vocals", "Mono-compatible width with almost no pitch movement.",
              { { ids::algorithm, 2.0f }, { ids::rate, 0.25f }, { ids::depth, 25.0f }, { ids::delay, 9.0f }, { ids::feedback, 0.0f },
                { ids::spread, 80.0f }, { ids::mix, 30.0f }, { ids::lowCut, 100.0f } } },
            { "Broken Carousel", "Creative", "Fast, deep, negative feedback: a warbling, seasick effect.",
              { { ids::algorithm, 0.0f }, { ids::rate, 5.2f }, { ids::depth, 85.0f }, { ids::delay, 6.0f }, { ids::feedback, -55.0f },
                { ids::spread, 100.0f }, { ids::mix, 60.0f }, { ids::drift, 70.0f }, { ids::color, 60.0f }, { ids::highCut, 7000.0f },
                { ids::output, -2.0f } } },
            { "Tight Doubler", "Vocals", "A short chorused copy beside the direct sound on each side: a quick double-tracked impression.",
              { { ids::algorithm, 1.0f }, { ids::rate, 0.9f }, { ids::depth, 30.0f }, { ids::delay, 40.0f }, { ids::feedback, 0.0f },
                { ids::spread, 100.0f }, { ids::mix, 50.0f }, { ids::drift, 30.0f }, { ids::lowCut, 140.0f } } },
        };
        return presets;
    }
}
