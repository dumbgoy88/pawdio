# Progress

## 2026-12-29 — Phase 1
- Inspected the machine: CachyOS, Plasma 6.8 Wayland, Qt 6.12, PipeWire 1.6.12, WirePlumber 0.5.21.
- Output in daily use: Denon AVR over HDMI, 5.1 (FL FR FC LFE RL RR). Also USB stereo and onboard 5.1.
- The user has their own `~/.local/bin/rear-stereo` virtual sink and Plasma applet. Coexist with it.
- Never test against the live audio session. `tests/sandbox.sh` runs an isolated PipeWire.
