#include "PresetManager.h"

namespace lrc::presets
{
    namespace
    {
        const juce::Identifier tagPreset ("LittleRedCabinPreset"), tagValue ("Value"),
                               tagCurrent ("CurrentPreset"), tagAB ("ABComparison"), tagSlot ("Slot");

        juce::String valuesToString (const ValueMap& m)
        {
            juce::String s;
            for (auto& [id, v] : m) s << juce::String (id) << '=' << juce::String (v, 6) << ';';
            return s;
        }
        ValueMap valuesFromString (const juce::String& s)
        {
            ValueMap m;
            for (auto& item : juce::StringArray::fromTokens (s, ";", ""))
            {
                const int eq = item.indexOfChar ('=');
                if (eq > 0) m[item.substring (0, eq).toStdString()] = item.substring (eq + 1).getFloatValue();
            }
            return m;
        }
    }

    PresetManager::PresetManager (juce::AudioProcessorValueTreeState& state, const params::ParameterRegistry& reg,
                                  juce::String effectTypeId, int effectVersion, juce::File userDirectory,
                                  std::vector<std::string> idsNotInPresets)
        : apvts (state), registry (reg), typeId (std::move (effectTypeId)), version (effectVersion),
          userDir (std::move (userDirectory)), excluded (std::move (idsNotInPresets))
    {
        reference = completed ({});
    }

    bool PresetManager::isExcluded (const std::string& id) const
    {
        return std::find (excluded.begin(), excluded.end(), id) != excluded.end();
    }

    ValueMap PresetManager::completed (const ValueMap& v) const
    {
        ValueMap out;
        for (const auto& d : registry.all())
        {
            if (isExcluded (d.id)) continue;
            const auto it = v.find (d.id);
            out[d.id] = d.clamp (it != v.end() ? it->second : d.defaultValue);
        }
        return out;
    }

    void PresetManager::setFactoryPresets (std::vector<PresetData> p)
    {
        factory = std::move (p);
        for (auto& f : factory) { f.isFactory = true; f.values = completed (f.values); }
        rescanUserPresets();
    }

    void PresetManager::rescanUserPresets()
    {
        presets = factory;
        if (userDir.isDirectory())
        {
            auto files = userDir.findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension);
            files.sort();
            for (auto& f : files)
                if (auto p = fromXmlString (f.loadFileAsString()))
                {
                    p->file = f;
                    p->isFactory = false;
                    presets.push_back (*p);
                }
        }
        currentIndex = indexOf (currentName);
        changed();
    }

    int PresetManager::indexOf (const juce::String& name) const
    {
        for (size_t i = 0; i < presets.size(); ++i)
            if (presets[i].name == name) return (int) i;
        return -1;
    }

    ValueMap PresetManager::captureCurrent() const
    {
        ValueMap m;
        for (const auto& d : registry.all())
        {
            if (isExcluded (d.id)) continue;
            if (auto* p = apvts.getParameter (d.id))
                m[d.id] = p->convertFrom0to1 (p->getValue());
        }
        return m;
    }

    bool PresetManager::isModified() const
    {
        const auto now = captureCurrent();
        for (const auto& d : registry.all())
        {
            if (isExcluded (d.id)) continue;
            const auto a = now.find (d.id), b = reference.find (d.id);
            if (a == now.end() || b == reference.end()) continue;
            const float tolerance = 1.0e-4f * (d.maxValue - d.minValue);
            if (std::abs (a->second - b->second) > tolerance) return true;
        }
        return false;
    }

    void PresetManager::applyValues (const ValueMap& values)
    {
        const auto full = completed (values);
        for (auto& [id, v] : full)
            if (auto* p = apvts.getParameter (id))
            {
                const float n = p->convertTo0to1 (v);
                if (std::abs (n - p->getValue()) < 1.0e-7f) continue;
                p->beginChangeGesture();
                p->setValueNotifyingHost (n);
                p->endChangeGesture();
            }
    }

    void PresetManager::loadPreset (int index)
    {
        if (index < 0 || index >= getNumPresets()) return;
        if (auto* um = apvts.undoManager) um->beginNewTransaction ("Load preset");
        const auto& p = presets[(size_t) index];
        applyValues (p.values);
        currentIndex = index;
        currentName = p.name;
        reference = completed (p.values);
        changed();
    }

    void PresetManager::loadNext()
    {
        if (getNumPresets() == 0) return;
        loadPreset (currentIndex < 0 ? 0 : (currentIndex + 1) % getNumPresets());
    }

    void PresetManager::loadPrevious()
    {
        if (getNumPresets() == 0) return;
        loadPreset (currentIndex < 0 ? getNumPresets() - 1 : (currentIndex + getNumPresets() - 1) % getNumPresets());
    }

    void PresetManager::markExternalChange (const juce::String& newName, bool adoptAsReference)
    {
        if (newName.isNotEmpty())
        {
            currentName = newName;
            currentIndex = indexOf (newName);
        }
        if (adoptAsReference) reference = captureCurrent();
        changed();
    }

    juce::String PresetManager::toXmlString (const PresetData& p) const
    {
        juce::XmlElement xml (tagPreset);
        xml.setAttribute ("format", formatVersion);
        xml.setAttribute ("effect", typeId);
        xml.setAttribute ("effectVersion", version);
        xml.setAttribute ("name", p.name);
        xml.setAttribute ("category", p.category);
        if (p.description.isNotEmpty()) xml.setAttribute ("description", p.description);
        for (auto& [id, v] : completed (p.values))
        {
            auto* e = xml.createNewChildElement (tagValue);
            e->setAttribute ("id", juce::String (id));
            e->setAttribute ("value", (double) v);
        }
        return xml.toString();
    }

    std::optional<PresetData> PresetManager::fromXmlString (const juce::String& text) const
    {
        const auto xml = juce::parseXML (text);
        if (xml == nullptr || ! xml->hasTagName (tagPreset)) return std::nullopt;
        if (xml->getStringAttribute ("effect") != typeId) return std::nullopt;
        if (xml->getIntAttribute ("format", 0) < 1) return std::nullopt;
        // A newer format version may add attributes; the value list stays readable.

        PresetData p;
        p.name = xml->getStringAttribute ("name").trim();
        p.category = xml->getStringAttribute ("category", "User");
        p.description = xml->getStringAttribute ("description");
        if (p.name.isEmpty()) return std::nullopt;
        for (auto* e : xml->getChildWithTagNameIterator (tagValue.toString()))
        {
            const auto id = e->getStringAttribute ("id").toStdString();
            const double v = e->getDoubleAttribute ("value", std::nan (""));
            if (registry.find (id) != nullptr && std::isfinite (v)) p.values[id] = (float) v;
        }
        p.values = completed (p.values);
        return p;
    }

    bool PresetManager::saveUserPreset (const juce::String& rawName, juce::String* error)
    {
        const auto name = rawName.trim();
        if (name.isEmpty()) { if (error) *error = "The preset needs a name."; return false; }
        for (auto& f : factory)
            if (f.name.equalsIgnoreCase (name)) { if (error) *error = "A factory preset already has this name."; return false; }
        if (! userDir.createDirectory()) { if (error) *error = "Could not create the preset folder."; return false; }

        PresetData p;
        p.name = name;
        p.category = "User";
        p.values = captureCurrent();
        const auto file = userDir.getChildFile (juce::File::createLegalFileName (name) + fileExtension);
        if (! file.replaceWithText (toXmlString (p)))
        {
            if (error) *error = "Could not write " + file.getFullPathName();
            return false;
        }
        currentName = name;
        reference = completed (p.values);
        rescanUserPresets();
        return true;
    }

    bool PresetManager::deleteUserPreset (int index)
    {
        if (index < 0 || index >= getNumPresets() || presets[(size_t) index].isFactory) return false;
        const bool ok = presets[(size_t) index].file.moveToTrash() || presets[(size_t) index].file.deleteFile();
        rescanUserPresets();
        return ok;
    }

    void PresetManager::writeState (juce::ValueTree& parent) const
    {
        juce::ValueTree t (tagCurrent);
        t.setProperty ("name", currentName, nullptr);
        t.setProperty ("reference", valuesToString (reference), nullptr);
        parent.removeChild (parent.getChildWithName (tagCurrent), nullptr);
        parent.appendChild (t, nullptr);
    }

    void PresetManager::readState (const juce::ValueTree& parent)
    {
        const auto t = parent.getChildWithName (tagCurrent);
        if (! t.isValid()) { reference = captureCurrent(); changed(); return; }
        currentName = t.getProperty ("name", "Default").toString();
        currentIndex = indexOf (currentName);
        reference = completed (valuesFromString (t.getProperty ("reference").toString()));
        changed();
    }

    // ---------------------------------------------------------------------------------

    void ABComparison::select (int slot)
    {
        slot &= 1;
        if (slot == active) return;
        slots[active] = presets.captureCurrent();
        if (slots[slot].empty()) slots[slot] = slots[active];
        active = slot;
        presets.applyValues (slots[slot]);
        presets.markExternalChange();
    }

    void ABComparison::writeState (juce::ValueTree& parent) const
    {
        juce::ValueTree t (tagAB);
        t.setProperty ("active", active, nullptr);
        t.setProperty ("a", valuesToString (slots[0]), nullptr);
        t.setProperty ("b", valuesToString (slots[1]), nullptr);
        parent.removeChild (parent.getChildWithName (tagAB), nullptr);
        parent.appendChild (t, nullptr);
    }

    void ABComparison::readState (const juce::ValueTree& parent)
    {
        const auto t = parent.getChildWithName (tagAB);
        if (! t.isValid()) return;
        active = juce::jlimit (0, 1, (int) t.getProperty ("active", 0));
        slots[0] = valuesFromString (t.getProperty ("a").toString());
        slots[1] = valuesFromString (t.getProperty ("b").toString());
    }
}
