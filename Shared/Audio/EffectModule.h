#pragma once

// The lightweight interface every Little Red Cabin effect implements.
//
// One EffectModule = one independent processing instance: it owns all of its state
// (delay lines, filters, modulators, parameter values). The standalone plugin
// wrapper and the future FLORA host both drive effects only through this interface,
// so the DSP is identical in both. No JUCE types appear here.

#include "../Parameters/ParameterRegistry.h"
#include <string>

namespace lrc::dsp { struct FrameVisualState; }

namespace lrc::dsp
{
    struct ProcessSpec
    {
        double sampleRate = 48000.0;
        int maxBlockSize = 512;
        int numChannels = 2;   // 1 or 2
    };

    // Optional musical context for tempo-synced effects.
    struct TransportInfo
    {
        double bpm = 0.0;      // 0 = unknown
        bool isPlaying = false;
    };

    struct EffectDescriptor
    {
        const char* typeId;    // stable type id, e.g. "lrc.chorus" (never changes)
        const char* name;      // display name
        int version;           // bumped when the parameter set changes
    };

    class EffectModule
    {
    public:
        virtual ~EffectModule() = default;

        virtual const EffectDescriptor& getDescriptor() const noexcept = 0;

        // Allocates everything the audio thread will need. Not real-time safe.
        virtual void prepare (const ProcessSpec& spec) = 0;
        // Clears delay lines and filter state without allocating.
        virtual void reset() noexcept = 0;
        // Processes in place. channels[c][i], numChannels must not exceed prepare().
        virtual void process (float* const* channels, int numChannels, int numSamples,
                              const TransportInfo& transport) noexcept = 0;

        // Click-free bypass (the module crossfades internally).
        virtual void setBypassed (bool shouldBypass) noexcept = 0;
        virtual bool isBypassed() const noexcept = 0;

        virtual int getLatencySamples() const noexcept { return 0; }
        // How long the output keeps ringing after the input stops, for the current
        // settings (seconds).
        virtual double getTailSeconds() const noexcept = 0;

        // Parameter access. The state's values are atomics, so a UI, a host wrapper or
        // a randomizer may write them from any thread; the module reads them once per
        // block and smooths them.
        virtual params::ParameterState& getParameters() noexcept = 0;

        // Meters, auto gain and band state published by the shared EffectFrame (see
        // EffectFrame.h), or nullptr if the effect does not use one.
        virtual const FrameVisualState* getFrameVisualState() const noexcept { return nullptr; }
        const params::ParameterState& getParameters() const noexcept
        {
            return const_cast<EffectModule*> (this)->getParameters();
        }

        std::string saveState() const
        {
            const auto& d = getDescriptor();
            return getParameters().serialise (d.typeId, d.version);
        }
        bool loadState (const std::string& text)
        {
            return getParameters().deserialise (text, getDescriptor().typeId);
        }
    };
}
