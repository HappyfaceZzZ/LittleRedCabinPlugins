#pragma once

// Randomization locks of one effect instance: per parameter, plus a module lock
// (the whole effect is skipped by a randomizer, used by FLORA's chain randomizer).
// Message-thread only; the audio thread never reads it.

#include "../Parameters/ParameterRegistry.h"
#include <functional>
#include <sstream>

namespace lrc::random
{
    class ParameterLocks
    {
    public:
        explicit ParameterLocks (const params::ParameterRegistry& r) : registry (r), locked ((size_t) r.size(), false) {}

        bool isLocked (int index) const { return index >= 0 && (size_t) index < locked.size() && locked[(size_t) index]; }
        bool isLocked (const std::string& id) const { return isLocked (registry.indexOf (id)); }
        void setLocked (int index, bool shouldLock)
        {
            if (index < 0 || (size_t) index >= locked.size() || locked[(size_t) index] == shouldLock) return;
            locked[(size_t) index] = shouldLock;
            changed();
        }
        void setLocked (const std::string& id, bool shouldLock) { setLocked (registry.indexOf (id), shouldLock); }
        void toggle (int index) { setLocked (index, ! isLocked (index)); }

        bool isModuleLocked() const { return moduleLocked; }
        void setModuleLocked (bool b) { if (b != moduleLocked) { moduleLocked = b; changed(); } }

        // Lock mask for the engine (module lock = everything locked).
        std::vector<bool> mask() const
        {
            if (moduleLocked) return std::vector<bool> (locked.size(), true);
            return locked;
        }

        // "id,id,id|module" - stable across parameter reordering.
        std::string serialise() const
        {
            std::string s;
            for (size_t i = 0; i < locked.size(); ++i)
                if (locked[i]) { if (! s.empty()) s += ','; s += registry[(int) i].id; }
            if (moduleLocked) s += "|module";
            return s;
        }
        void deserialise (const std::string& text)
        {
            std::fill (locked.begin(), locked.end(), false);
            moduleLocked = text.find ("|module") != std::string::npos;
            std::stringstream ss (text.substr (0, text.find ('|')));
            std::string id;
            while (std::getline (ss, id, ','))
            {
                const int i = registry.indexOf (id);
                if (i >= 0) locked[(size_t) i] = true;
            }
            changed();
        }

        std::function<void()> onChange;

    private:
        const params::ParameterRegistry& registry;
        std::vector<bool> locked;
        bool moduleLocked = false;
        void changed() { if (onChange) onChange(); }
    };
}
