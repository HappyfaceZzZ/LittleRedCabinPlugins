#pragma once

// Framework-independent description of one effect parameter.
//
// Identity: every parameter has a short, stable *local* id ("rate", "mix"). The id
// never contains the effect's position in a chain. A standalone plugin uses the local
// id directly as its host parameter id. A future FLORA host gives each module
// instance a stable instance id and addresses parameters as "<instance>.<local id>"
// (see Flora/README.md), so reordering modules never changes a parameter's identity.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace lrc::params
{
    enum class Scale { linear, logarithmic };

    enum class Unit { none, hertz, percent, milliseconds, decibels, degrees, choice, toggle, semitones };

    struct ParameterDefinition
    {
        std::string id;            // stable local id, ASCII, never reused for another meaning
        std::string name;          // display name ("Rate")
        Unit unit = Unit::none;
        float minValue = 0.0f, maxValue = 1.0f, defaultValue = 0.0f;
        Scale scale = Scale::linear;
        float step = 0.0f;         // 0 = continuous
        std::vector<std::string> choices;   // for Unit::choice
        std::string description;   // tooltip text
        bool automatable = true;
        bool advanced = false;     // shown in the expandable advanced section
        int versionHint = 1;       // host parameter version (JUCE ParameterID version)

        bool isChoice() const noexcept { return unit == Unit::choice; }
        bool isToggle() const noexcept { return unit == Unit::toggle; }
        bool isDiscrete() const noexcept { return isChoice() || isToggle() || step > 0.0f; }

        float clamp (float v) const noexcept
        {
            if (! std::isfinite (v)) return defaultValue;
            v = std::clamp (v, minValue, maxValue);
            if (isChoice() || isToggle()) return std::round (v);
            if (step > 0.0f) return minValue + std::round ((v - minValue) / step) * step;
            return v;
        }

        // Plain value <-> 0..1 (the perceptual mapping used by knobs, hosts, randomizer)
        float toNormalised (float v) const noexcept
        {
            v = clamp (v);
            if (maxValue <= minValue) return 0.0f;
            if (scale == Scale::logarithmic && minValue > 0.0f)
                return std::log (v / minValue) / std::log (maxValue / minValue);
            return (v - minValue) / (maxValue - minValue);
        }
        float fromNormalised (float n) const noexcept
        {
            n = std::clamp (std::isfinite (n) ? n : 0.0f, 0.0f, 1.0f);
            if (scale == Scale::logarithmic && minValue > 0.0f)
                return clamp (minValue * std::pow (maxValue / minValue, n));
            return clamp (minValue + n * (maxValue - minValue));
        }

        // Human-readable value with unit, ASCII only (hosts and JUCE strings).
        std::string format (float v, bool withUnit = true) const
        {
            v = clamp (v);
            char buf[64];
            switch (unit)
            {
                case Unit::hertz:
                    if (v >= 1000.0f)     std::snprintf (buf, sizeof (buf), "%.1fk", v / 1000.0f);
                    else if (v >= 100.0f) std::snprintf (buf, sizeof (buf), "%.0f", v);
                    else if (v >= 10.0f)  std::snprintf (buf, sizeof (buf), "%.1f", v);
                    else                  std::snprintf (buf, sizeof (buf), "%.2f", v);
                    return std::string (buf) + (withUnit ? " Hz" : "");
                case Unit::percent:
                    std::snprintf (buf, sizeof (buf), "%.0f", v);
                    return std::string (buf) + (withUnit ? "%" : "");
                case Unit::milliseconds:
                    std::snprintf (buf, sizeof (buf), v < 10.0f ? "%.1f" : "%.0f", v);
                    return std::string (buf) + (withUnit ? " ms" : "");
                case Unit::decibels:
                    if (std::abs (v) < 0.05f) return withUnit ? "0.0 dB" : "0.0";
                    std::snprintf (buf, sizeof (buf), "%+.1f", v);
                    return std::string (buf) + (withUnit ? " dB" : "");
                case Unit::degrees:
                    std::snprintf (buf, sizeof (buf), "%.0f", v);
                    return std::string (buf) + (withUnit ? " deg" : "");
                case Unit::semitones:
                    if (std::abs (v) < 0.05f) return withUnit ? "0 st" : "0";
                    std::snprintf (buf, sizeof (buf), "%+.0f", v);
                    return std::string (buf) + (withUnit ? " st" : "");
                case Unit::choice:
                {
                    const auto i = (size_t) std::clamp ((int) v, 0, (int) choices.size() - 1);
                    return choices.empty() ? std::string() : choices[i];
                }
                case Unit::toggle:
                    return v >= 0.5f ? "On" : "Off";
                case Unit::none:
                default:
                    std::snprintf (buf, sizeof (buf), "%.2f", v);
                    return buf;
            }
        }

        // Parses user text ("14", "14 ms", "1.2k", "Ensemble"); returns false if invalid.
        bool parse (const std::string& text, float& out) const
        {
            std::string t;
            for (char c : text) if (c != ' ') t += (char) std::tolower ((unsigned char) c);
            if (t.empty()) return false;
            if (isChoice())
            {
                for (size_t i = 0; i < choices.size(); ++i)
                {
                    std::string c;
                    for (char ch : choices[i]) if (ch != ' ') c += (char) std::tolower ((unsigned char) ch);
                    if (c == t) { out = (float) i; return true; }
                }
            }
            if (isToggle())
            {
                if (t == "on" || t == "1" || t == "true")  { out = 1.0f; return true; }
                if (t == "off" || t == "0" || t == "false") { out = 0.0f; return true; }
                return false;
            }
            char* end = nullptr;
            double v = std::strtod (t.c_str(), &end);
            if (end == t.c_str()) return false;
            if (*end == 'k') v *= 1000.0;
            if (! std::isfinite (v)) return false;
            out = clamp ((float) v);
            return true;
        }
    };
}
