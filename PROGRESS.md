# Progress

Read [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) first. Run `tests/run.sh` before and after changes.
**Never test against the live audio session**: `tests/sandbox.sh <command>` gives a private one.

## State: 0.1.2, all planned phases done (2026-12-30)

| Phase | Result |
|---|---|
| 1 Discovery | CachyOS, Plasma 6.8 Wayland, Qt 6.12, PipeWire 1.6.12, WirePlumber 0.5.21. Main output: Denon AVR, HDMI 5.1 |
| 2 Mixer | Tray, popup, applications, devices, microphone, settings store with undo |
| 3 Surround | Seven modes, matrix editor, downmix, speaker test and calibration, bass redirection |
| 4 DSP | 19 effects, live updates, EQ editor with import/export, protection limiter, bypass |
| 5 Profiles | Nine built in, own profiles, rules, import/export, shortcuts, `pawdioctl` |
| 6 Visuals | Codex: control kit, Pip, icons, then a full pass over every screen (docs/DESIGN-NOTES.md) |
| 7 Testing | 49 test groups, measurements, Arch package, documentation |

## What has been verified, and how

**On virtual devices, by recording and measuring the signal:** all surround modes, native 5.1
passthrough, mixed playback, 7.1, downmix, speaker trim/delay/polarity/swap, bass redirection, EQ
against theory (±0.35 dB), every effect type, limiter ceilings, bypass, latency, live updates,
missing and broken plugins, microphone chain, noise suppression, combined output, speaker test.

**On a virtual audio server:** hotplug, server restart, default changes, engine crash and hang, app
exit, recovery, volume and rule persistence, manual choices versus rules, damaged settings.

**On a private KWin session:** popup position on four edges, a corner, a second monitor, and at 1,
1.25, 1.5 and 2x scale. Mouse and keyboard use were tested offscreen.

**On the real hardware, read only:** devices, names, formats, volumes and meters. Nothing was changed.

**In the live Plasma session (100% monitor plus 200% TV):** the mixer opens on the TV above the tray,
from a click and from a shortcut or script.

**By ear on the Denon AVR (5.1 over HDMI), by the user:** the speaker test plays on the right speaker
for every channel, without processing.

**Not verified:**
- Surround modes, effects and profiles on the real Denon; anything on the USB or onboard outputs.
- Bluetooth and headphone-jack detection.
- Tray scroll, middle click, menu, Plasma's volume display and global shortcuts in a live Plasma panel.
- Push to talk, "Hear myself", X11, and use with a screen reader (names are checked, Orca was not run).
- Living side by side with a running EasyEffects.

## Measurements (Ryzen 9 7950X3D, sandbox, `tests/measure.py`)

| Situation | CPU of one core | Memory (PSS) |
|---|---|---|
| Tray only | 0.00% | 9 MB |
| Mixer open with meters | 0.20% | 25 MB |
| Engine, Movies on 5.1 | 0.50% | 50 MB |
| Engine bypassed, or nothing playing | 0.00% | 50 MB |

These use offscreen software rendering; with a GPU driver loaded the interface needs more memory.
Added latency: equalizer 0.00 ms, protection limiter 3.00 ms.

## Known limits

- Only the default output (and default microphone) is processed. Streams sent to another output play
  untouched there.
- Per application you can choose all processing, no surround fill, or none; not a separate chain.
- Starting a stream can play a few milliseconds unprocessed before it is moved to the chain.
- Adding, removing or reordering effects rebuilds the chain; a short gap is possible.
- Not implemented: ducking, volume fades, per-effect level meters, presets for effects other than the
  equalizer, choosing a device's sample rate, translations.

## Lessons worth keeping

- `EnumFormat` on a stream node gives the application's real channel count; its ports do not.
- A filter chain can load and still fail when audio starts: hence the watchdog in `Engine::isStuck`.
- libpulse cannot cancel a stream that is still being created; see `PulseStream::closeStream`.
- Virtual sinks report volume 0 for channels 3+ until set once; see `DeviceEntry::setVolume`.
- WirePlumber may restore a new stream's volume after Pawdio does; see `AppEntry::attach`.
- Plasma sends tray clicks in physical pixels from the screen's logical corner; see `locateIcon`.
- A layer surface needs `LayerShellQt::Window::setScreen`; `QWindow::setScreen` is ignored on first show.
- QML `visibleChildren` is empty while the parent is hidden, so never bind a parent's visibility to it.
  0.1.1 shipped with a blank Settings page because of this.
- moc does not understand raw string literals in tests.
