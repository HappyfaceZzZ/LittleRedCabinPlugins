#pragma once

// ParameterRegistry: the ordered list of an effect's parameter definitions.
// ParameterState: the live values of one effect *instance* (lock-free atomics), plus
// a small versioned text serialization that does not depend on any framework.
//
// One registry is shared (read-only) by all instances of an effect type; each
// instance owns its own ParameterState, so instances never share mutable state.

#include "ParameterDefinition.h"
#include <atomic>
#include <memory>
#include <sstream>

namespace lrc::params
{
    class ParameterRegistry
    {
    public:
        ParameterRegistry() = default;
        explicit ParameterRegistry (std::vector<ParameterDefinition> d) : defs (std::move (d)) {}

        int size() const noexcept { return (int) defs.size(); }
        const ParameterDefinition& operator[] (int i) const { return defs[(size_t) i]; }
        const std::vector<ParameterDefinition>& all() const noexcept { return defs; }

        int indexOf (const std::string& id) const noexcept
        {
            for (size_t i = 0; i < defs.size(); ++i)
                if (defs[i].id == id) return (int) i;
            return -1;
        }
        const ParameterDefinition* find (const std::string& id) const noexcept
        {
            const int i = indexOf (id);
            return i >= 0 ? &defs[(size_t) i] : nullptr;
        }

    private:
        std::vector<ParameterDefinition> defs;
    };

    class ParameterState
    {
    public:
        explicit ParameterState (const ParameterRegistry& r)
            : registry (r), values (std::make_unique<std::atomic<float>[]> ((size_t) r.size()))
        {
            resetToDefaults();
        }

        const ParameterRegistry& getRegistry() const noexcept { return registry; }
        int size() const noexcept { return registry.size(); }

        // Real-time safe (relaxed atomics; each value is independent).
        float get (int index) const noexcept { return values[(size_t) index].load (std::memory_order_relaxed); }
        void  set (int index, float plain) noexcept
        {
            values[(size_t) index].store (registry[index].clamp (plain), std::memory_order_relaxed);
        }

        float get (const std::string& id) const noexcept { const int i = registry.indexOf (id); return i >= 0 ? get (i) : 0.0f; }
        bool  set (const std::string& id, float v) noexcept
        {
            const int i = registry.indexOf (id);
            if (i < 0) return false;
            set (i, v);
            return true;
        }

        void resetToDefaults() noexcept
        {
            for (int i = 0; i < registry.size(); ++i) set (i, registry[i].defaultValue);
        }

        // Text format, one "id=value" per line after a header:
        //   lrc-state 1 <effectTypeId> <effectVersion>
        // Unknown ids are ignored and missing ids keep their defaults, so states from
        // older or newer versions of an effect load safely.
        std::string serialise (const std::string& effectTypeId, int effectVersion) const
        {
            std::ostringstream s;
            s.imbue (std::locale::classic());
            s << "lrc-state 1 " << effectTypeId << ' ' << effectVersion << '\n';
            s.precision (9);
            for (int i = 0; i < registry.size(); ++i)
                s << registry[i].id << '=' << get (i) << '\n';
            return s.str();
        }

        bool deserialise (const std::string& text, const std::string& effectTypeId)
        {
            std::istringstream s (text);
            s.imbue (std::locale::classic());
            std::string magic, type;
            int formatVersion = 0, effectVersion = 0;
            if (! (s >> magic >> formatVersion >> type >> effectVersion)) return false;
            if (magic != "lrc-state" || formatVersion < 1 || type != effectTypeId) return false;

            resetToDefaults();
            std::string line;
            while (std::getline (s, line))
            {
                const auto eq = line.find ('=');
                if (eq == std::string::npos) continue;
                std::istringstream vs (line.substr (eq + 1));
                vs.imbue (std::locale::classic());
                float v = 0.0f;
                if (vs >> v) set (line.substr (0, eq), v);
            }
            return true;
        }

    private:
        const ParameterRegistry& registry;
        std::unique_ptr<std::atomic<float>[]> values;
    };
}
