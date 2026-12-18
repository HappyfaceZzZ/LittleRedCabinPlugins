<p align="center">
  <a href="../README.md">Hem</a> &nbsp;·&nbsp;
  <a href="../Plugins/Chorus/README.md">Krusning</a> &nbsp;·&nbsp;
  <a href="../Plugins/Delay/README.md">Eko</a> &nbsp;·&nbsp;
  <a href="../Plugins/Saturator/README.md">Brasa</a> &nbsp;·&nbsp;
  <a href="../Plugins/Reverb/README.md">Norrsken</a> &nbsp;·&nbsp;
  <a href="../Plugins/L.U.P.P/README.md">L.U.P.P</a> &nbsp;·&nbsp;
  <b>FLORA</b>
</p>

# FLORA — design notes

FLORA is the future modular effects platform from Little Red Cabin. There is no FLORA code yet;
this folder records the decisions the shared foundation already makes for it, so Chorus, Delay
and every later effect can be hosted without changes. L.U.P.P is a separate product and must not
depend on anything here.

## What an effect provides

Each effect is an `lrc::dsp::EffectModule` (Shared/Audio/EffectModule.h):

- `getDescriptor()`: stable `typeId` (e.g. `lrc.chorus`, `lrc.delay`), display name, state version
- `prepare / reset / process(float* const*, channels, samples, TransportInfo)`: no JUCE,
  no allocation or locks in `process`
- `setBypassed`: click-free bypass inside the module
- `getLatencySamples`, `getTailSeconds`
- `getParameters()`: a `ParameterState` built from a static `ParameterRegistry`
- `getFrameVisualState()`: the shared meter/display values (mix, bypass, auto gain, band,
  peaks, block counter), so a host draws meters for any module without knowing its type

The outer processing every effect shares (input sanitising, focus band split, equal-power
mix, auto gain, output gain, bypass ramp, peaks) is `dsp::EffectFrame`
(Shared/Audio/EffectFrame.h). An effect only writes its wet path between `frame.input()` and
`frame.output()`, so a new effect gets the band, auto gain and bypass behaviour for free.

The UI of an effect comes in two sizes that bind to the same parameters through an
`EffectUiContext` (Shared/UI/EffectUiContext.h):

- an expanded editor (`ChorusEditor`, `DelayEditor`: 1000 x 480 logical, body only, derived
  from `ui::EffectEditorBody`)
- a compact canvas module (`ChorusCompactEditor`, `DelayCompactEditor`: 240 x 360)

The standalone VST3 / Standalone wrapper is shared too (Shared/Plugin): `EffectAudioProcessor`
and `EffectPluginEditor` take an `EffectInfo` (registry, descriptor, presets, profiles, names,
switches that presets or Randomize leave alone), so an effect's plugin is a ~30-line subclass.
FLORA does not need this layer; it hosts the modules directly.

## Shared per-effect features

Every effect appends `params::common::addFocusBand` and `addAutoGain` to its registry
(Shared/Parameters/CommonParameters.h) and runs them through `dsp::EffectFrame`, with the same ids (`bandOn`, `bandLow`, `bandHigh`, `bandSolo`, `autoGain`). In a
FLORA chain this gives every module its own focus band and level matching. A chain-level auto
gain (input of the chain vs. its output) can use the same class. Band solo and auto gain are
monitoring settings, not sound: presets and the randomizer leave them alone.

Effects with a tail (Delay) switch on the auto gain's input gate (`AutoGain::setInputGate`):
it only measures while the input is playing and holds its correction while the repeats ring
out, so a stopping input neither pumps the level nor lifts the tail. A chain-level auto gain
should do the same as soon as any module in the chain has a long tail.

Full multiband (2-6 bands with their own settings) is intentionally not part of
this: it multiplies the parameters per effect. If it is wanted later, FLORA can build it as a
"split" node (N-way LR4 split with parallel sub-chains), reusing FocusBand's filters.

## Identity: instances, not positions

- Every module in a chain gets an **instance id** when it is created (short random string,
  e.g. `c7f2`). The id is stored in the session and never changes when the module moves.
- Chain order is a separate list of instance ids. Reordering only changes that list.
- Never use the chain position as an identity, in state, automation or presets.

## Host parameters

DAWs need a fixed parameter list, but a chain changes. The plan:

1. Each module's parameters exist inside FLORA under `<instanceId>.<paramId>`
   (`JuceParameterBridge::addToLayout(layout, registry, prefix)` already takes the prefix).
2. FLORA exposes a fixed **pool of automation slots** to the host (e.g. 128 slots named
   "Slot 1" ...). A slot is assigned to `<instanceId>.<paramId>` when the user (or an
   auto-assign rule for the most used macro parameters) maps it, and the slot then shows
   that parameter's name and value text.
3. The slot map is part of the saved state. Moving a module keeps its slots. Deleting a module
   frees its slots (the host sees "unassigned"), so existing automation never controls a
   different parameter by surprise.

## State

The session state is: format version, chain order (instance ids), and per instance
`{ typeId, instanceId, effect state version, ParameterState::serialise() text, locks, UI flags }`.
`ParameterState::deserialise` ignores unknown ids and keeps defaults for missing ones. An
effect's `version` lets it migrate old states.

## Randomization across a chain

- Each effect ships its own `RandomizationProfile`s with constraints, dependencies and gain
  rules (Effects/Chorus/ChorusRandomizer.h, Effects/Delay/DelayRandomizer.h, with the same
  seven profile ids).
- A chain-level profile (e.g. "Warm") maps to a profile per effect type; types without a
  matching profile use their "Subtle" profile.
- Seeds: chain seed → per instance seed = hash(chainSeed, instanceId), then per parameter
  stream as today. The same seed and chain give the same result, regardless of module order.
- `ParameterLocks` per instance: the parameter locks plus a module lock (the compact view's
  lock button). A locked module is skipped entirely.
- One chain randomize is one undo step.

## Open questions

- Sample-accurate automation inside FLORA (today parameters are read once per block).
- Latency compensation inside a chain when an effect reports latency (Chorus and Delay report 0).
- Infinite tails (Delay's Freeze) in a chain: the chain's tail is infinite as long as one module's is.
- Parallel branches and wet/dry per branch.
