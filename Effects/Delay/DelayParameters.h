#pragma once

// Delay parameter set. The ids are the persistent identity of each control (host
// automation, presets, saved projects): never rename or reuse one. New parameters
// are appended; the order here is only the display/registration order.

#include "../../Shared/Parameters/CommonParameters.h"
#include "../../Shared/Parameters/ParameterRegistry.h"

namespace lrc::delay
{
    enum class Algorithm { tape = 0, digital = 1, diffuse = 2 };
    inline constexpr int numAlgorithms = 3;

    namespace ids
    {
        inline constexpr const char* algorithm   = "algorithm";
        inline constexpr const char* time        = "time";
        inline constexpr const char* feedback    = "feedback";
        inline constexpr const char* tone        = "tone";
        inline constexpr const char* mod         = "mod";
        inline constexpr const char* width       = "width";
        inline constexpr const char* mix         = "mix";
        inline constexpr const char* sync        = "sync";
        inline constexpr const char* division    = "division";
        inline constexpr const char* offset      = "offset";
        inline constexpr const char* lowCut      = "lowCut";
        inline constexpr const char* highCut     = "highCut";
        inline constexpr const char* drive       = "drive";
        inline constexpr const char* duck        = "duck";
        inline constexpr const char* duckRelease = "duckRelease";
        inline constexpr const char* diffusion   = "diffusion";
        inline constexpr const char* lofi        = "lofi";        // 1.1
        inline constexpr const char* shift       = "shift";       // 1.1
        inline constexpr const char* msMode      = "msMode";      // 1.1
        inline constexpr const char* freeze      = "freeze";
        inline constexpr const char* output      = "output";
        inline constexpr const char* bypass      = "bypass";
        // Shared by all effects (Shared/Parameters/CommonParameters.h)
        using namespace params::common::ids;
    }

    // Registry index of each parameter (matches the order in registry()).
    enum Index : int
    {
        pAlgorithm, pTime, pFeedback, pTone, pMod, pWidth, pMix,
        pSync, pDivision, pOffset, pLowCut, pHighCut, pDrive, pDuck, pDuckRelease, pDiffusion, pFreeze,
        pOutput, pBandOn, pBandLow, pBandHigh, pBandSolo, pAutoGain, pBypass,
        pLofi, pShift, pMsMode,   // 1.1
        pDelta,                   // 1.2
        numParameters
    };

    inline constexpr float minTimeMs = 10.0f, maxTimeMs = 2000.0f, maxOffsetMs = 50.0f;

    // Tempo divisions: name and length of one echo in quarter notes.
    struct Division { const char* name; double quarters; };
    inline constexpr Division divisions[] = {
        { "1/32", 0.125 }, { "1/16 T", 1.0 / 6.0 }, { "1/16", 0.25 }, { "1/8 T", 1.0 / 3.0 }, { "1/16 D", 0.375 },
        { "1/8", 0.5 }, { "1/4 T", 2.0 / 3.0 }, { "1/8 D", 0.75 }, { "1/4", 1.0 }, { "1/2 T", 4.0 / 3.0 },
        { "1/4 D", 1.5 }, { "1/2", 2.0 }, { "1/2 D", 3.0 }, { "1 bar", 4.0 },
    };
    inline constexpr int numDivisions = (int) (sizeof (divisions) / sizeof (divisions[0]));
    inline constexpr int defaultDivision = 7;   // 1/8 D

    inline const params::ParameterRegistry& registry()
    {
        using params::ParameterDefinition;
        using params::Unit;
        using params::Scale;

        static const params::ParameterRegistry r = []
        {
            std::vector<ParameterDefinition> d;
            auto add = [&] (ParameterDefinition def) { d.push_back (std::move (def)); };
            auto advanced = [&] (ParameterDefinition def) { def.advanced = true; d.push_back (std::move (def)); };
            auto toggle = [] (const char* id, const char* name, const char* description)
            {
                ParameterDefinition t; t.id = id; t.name = name; t.unit = Unit::toggle;
                t.minValue = 0; t.maxValue = 1; t.defaultValue = 0; t.description = description;
                return t;
            };

            ParameterDefinition a; a.id = ids::algorithm; a.name = "Algorithm"; a.unit = Unit::choice;
            a.minValue = 0; a.maxValue = 2; a.defaultValue = 0; a.choices = { "Tape", "Digital", "Diffuse" };
            a.description = "Tape: warm, saturated repeats; time changes bend the pitch. Digital: clean and exact. "
                            "Diffuse: every repeat smears further into a room.";
            add (a);

            add ({ ids::time, "Time", Unit::milliseconds, minTimeMs, maxTimeMs, 375.0f, Scale::logarithmic, 0, {},
                   "Time between the repeats. With Sync on, a note value of the host tempo." });
            add ({ ids::feedback, "Feedback", Unit::percent, 0.0f, 100.0f, 35.0f, Scale::linear, 0, {},
                   "How much of each repeat is fed back. Safe at 100%: the repeats always die away (see Freeze)." });
            add ({ ids::tone, "Tone", Unit::percent, -100.0f, 100.0f, 0.0f, Scale::linear, 0, {},
                   "Filter in the feedback loop: left darkens, right thins out every repeat a little more." });
            add ({ ids::mod, "Mod", Unit::percent, 0.0f, 100.0f, 15.0f, Scale::linear, 0, {},
                   "Movement: wow and flutter (Tape), chorus on the repeats (Digital), drifting diffusion (Diffuse)." });
            add ({ ids::width, "Width", Unit::percent, 0.0f, 100.0f, 50.0f, Scale::linear, 0, {},
                   "0% mono, 50% stereo, 100% ping-pong (the repeats bounce between left and right)." });
            add ({ ids::mix, "Mix", Unit::percent, 0.0f, 100.0f, 30.0f, Scale::linear, 0, {},
                   "Dry/wet balance (equal-power). 0% is the untouched input." });

            advanced (toggle (ids::sync, "Sync", "Lock the time to the host tempo."));
            ParameterDefinition dv; dv.id = ids::division; dv.name = "Division"; dv.unit = Unit::choice;
            dv.minValue = 0; dv.maxValue = (float) (numDivisions - 1); dv.defaultValue = (float) defaultDivision;
            for (auto& x : divisions) dv.choices.push_back (x.name);
            dv.description = "Note value of the time when Sync is on (D = dotted, T = triplet).";
            advanced (dv);
            advanced ({ ids::offset, "Offset", Unit::milliseconds, -maxOffsetMs, maxOffsetMs, 0.0f, Scale::linear, 0, {},
                        "Extra time on one side: positive delays the right repeats, negative the left (swing, width)." });
            advanced ({ ids::lowCut, "Low Cut", Unit::hertz, 20.0f, 2000.0f, 60.0f, Scale::logarithmic, 0, {},
                        "High-pass filter in the feedback loop. Keeps the repeats out of the low end." });
            advanced ({ ids::highCut, "High Cut", Unit::hertz, 1000.0f, 20000.0f, 14000.0f, Scale::logarithmic, 0, {},
                        "Low-pass filter in the feedback loop." });
            advanced ({ ids::drive, "Drive", Unit::percent, 0.0f, 100.0f, 15.0f, Scale::linear, 0, {},
                        "Saturation of the signal going into the delay. Tape always saturates a little." });
            advanced ({ ids::duck, "Duck", Unit::percent, 0.0f, 100.0f, 0.0f, Scale::linear, 0, {},
                        "Turns the repeats down while you play, so they bloom in the gaps." });
            advanced ({ ids::duckRelease, "Release", Unit::milliseconds, 20.0f, 1000.0f, 250.0f, Scale::logarithmic, 0, {},
                        "How fast the repeats come back after you stop playing (Duck)." });
            advanced ({ ids::diffusion, "Diffusion", Unit::percent, 0.0f, 100.0f, 60.0f, Scale::linear, 0, {},
                        "How quickly the repeats smear into a wash (Diffuse)." });
            advanced (toggle (ids::freeze, "Freeze",
                              "Hold the repeats: no new input, nothing decays. A performance switch, not saved in presets."));

            ParameterDefinition o { ids::output, "Output", Unit::decibels, -12.0f, 12.0f, 0.0f, Scale::linear, 0.1f, {},
                                    "Output level after the mix." };
            add (o);

            params::common::addFocusBand (d);
            params::common::addAutoGain (d);

            ParameterDefinition b; b.id = ids::bypass; b.name = "Bypass"; b.unit = Unit::toggle;
            b.minValue = 0; b.maxValue = 1; b.defaultValue = 0; b.description = "Click-free bypass.";
            add (b);

            // Eko 1.1: loop effects and M/S (appended: existing ids and their order stay)
            advanced ({ ids::lofi, "Lo-Fi", Unit::percent, 0.0f, 100.0f, 0.0f, Scale::linear, 0, {},
                        "Lower sample rate and bit depth on every pass through the loop: each repeat gets grittier." });
            advanced ({ ids::shift, "Shift", Unit::semitones, -12.0f, 12.0f, 0.0f, Scale::linear, 1.0f, {},
                        "Pitch shift on every pass: the repeats climb (or fall) by this interval each time. +12 = shimmer." });
            ParameterDefinition ms; ms.id = ids::msMode; ms.name = "M/S"; ms.unit = Unit::choice;
            ms.minValue = 0; ms.maxValue = 2; ms.defaultValue = 0; ms.choices = { "Stereo", "Mid", "Side" };
            ms.description = "What goes into the delay: the whole stereo signal, only the middle (centred repeats), "
                             "or only the sides (the centre, e.g. bass and lead vocal, stays dry).";
            advanced (ms);
            params::common::addDelta (d);
            return params::ParameterRegistry (std::move (d));
        }();
        return r;
    }

    // Which controls matter for an algorithm (the UI disables the others).
    inline bool isRelevant (int paramIndex, Algorithm a) noexcept
    {
        if (paramIndex == pDiffusion) return a == Algorithm::diffuse;
        return true;
    }

    // Echo time for the given settings (tempo sync aware), clamped to the delay's range.
    inline float effectiveTimeMs (float timeMs, bool sync, int division, double bpm) noexcept
    {
        if (sync && bpm > 1.0)
        {
            const auto& dv = divisions[std::clamp (division, 0, numDivisions - 1)];
            return (float) std::clamp (dv.quarters * 60000.0 / bpm, (double) minTimeMs, (double) maxTimeMs);
        }
        return std::clamp (timeMs, minTimeMs, maxTimeMs);
    }
}
