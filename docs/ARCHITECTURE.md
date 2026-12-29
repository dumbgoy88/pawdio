# Architecture

Two programs and a command-line tool:

```
 applications ──► pawdio.stereo ──► pawdio.main ──► the real output device
      │          (2 → N upmix)     (effects, speakers, limiter)     ▲
      └───────────────── bypass, or no processing ──────────────────┘

 pawdio          Qt Quick interface and tray. Volume, routing, profiles, rules.
 pawdio-engine   Hosts PipeWire filter chains. No interface; survives pawdio closing.
 pawdioctl       D-Bus client for scripts, and `recover`.
```

## The rule everything follows

**The hardware always stays the default output.** The engine creates virtual sinks and points
individual streams at them through PipeWire's `default` metadata (`target.object`), as
EasyEffects does. If the engine quits, crashes or is killed, the sinks disappear and
WirePlumber links every stream straight to the device. No PipeWire or WirePlumber
configuration file is ever written, and Plasma's volume keys keep controlling the real device.

## Source layout

| Path | Purpose |
|---|---|
| `src/core` | Application identity, popup placement. No audio dependency. |
| `src/dsp` | Settings (JSON) → filter-chain graph, EQ maths, preset import. Pure functions. |
| `src/engine` | PipeWire client: modules, stream routing, watchdogs, D-Bus `org.pawdio.Engine`. |
| `src/audio` | QML-facing objects over KDE's `pulseaudio-qt`; meters, spectrum, speaker test. |
| `src/app` | Settings store with undo, processing model, profiles and rules, tray and windows. |
| `src/ladspa` | LADSPA wrapper around librnnoise. |
| `qml`, `qml/kit` | Screens, and the control kit with Pip (see [DESIGN-NOTES](DESIGN-NOTES.md)). |

**Why Qt Quick with its own controls?** The desktop theme's own cards are drawn in QML with hard
bevels; Breeze or Kirigami controls would look foreign there. The kit takes every colour from the
Qt palette, so it follows other colour schemes too.

**Why PulseAudio's API for the mixer?** It is what Plasma uses, it is event-driven, and
`pulseaudio-qt` already handles reconnects. The engine uses libpipewire directly because filter
chains and metadata need it.

**Why not embed EasyEffects or JamesDSP?** Neither handles more than two channels. Pawdio reuses the
same plugins (LSP, Calf, RNNoise) in PipeWire's own multichannel filter graph.

## Changing settings while sound plays

`dsp::Graph::signature()` describes a graph without its control values. If a change leaves the
signature alone (every gain, frequency, threshold and even the surround mode), new values are sent
to the running graph. Otherwise the engine starts a new chain beside the old one, waits for its
nodes, moves the streams, and removes the old chain 400 ms later.

## Failure handling

| Situation | What happens |
|---|---|
| PipeWire rejects a graph | It is skipped; sound plays unprocessed; the interface shows why. |
| A graph loads but fails when audio starts | A watchdog sees input running and output asleep, and removes the chain after 1.5 s. |
| A plugin package is missing | That effect is left out and named; the others run. |
| The engine crashes | Streams fall back to the device. It is restarted, but not more than a few times. |
| PipeWire restarts | Both programs reconnect and rebuild. |
| The output is unplugged | The chain is removed; it returns with the device. |
| The settings file is damaged | It is kept under another name and defaults are used. |
| Another virtual device is the default | Pawdio does not process, and says so. |

## Identifying applications

`identifyApp` never uses process or node IDs. In order: Steam's `SteamAppId`, the Windows program
name under Wine and Proton, the desktop application ID, the binary name, the stream's own
application name. "Same as…" in the mixer corrects a wrong guess and is remembered.
