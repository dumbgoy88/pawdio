<img src="assets/icons/pawdio-128.png" width="96" align="right" alt="">

# Pawdio

A small, native audio control center for KDE Plasma 6 and PipeWire. It lives in the system tray,
fits a Motif-style desktop, and is looked after by a puppy called Pip.

<img src="docs/screenshots/popup.png" alt="The mixer that opens from the tray"> <img src="docs/screenshots/surround.png" width="560" alt="Speaker setup with Pip in the listener's seat">

- **Mixer.** Volume, mute, output and processing per application. Streams are grouped by application and
  their volumes and outputs remembered.
- **Surround.** Stereo to 5.1 or 7.1 with modes for music and films, rear-only, or your own matrix.
  Real 5.1 material is never touched. Click a speaker to test, trim, delay, mute or swap it.
- **Effects.** Graphic and parametric equalizer, limiter, compressor, convolution, crossfeed,
  loudness, reverb and more, in any order. Imports AutoEQ, Equalizer APO and EasyEffects presets.
- **Profiles**, switched by hand or by rules: headphones in use, a device connected, a game running.
- **Microphone** noise suppression, gate, compressor and EQ, and a light when something is recording.
- **Visualizer.** With MilkDrop, projectM or similar in your application menu, the mixer has a button for it.
- **Safe.** The hardware always stays the default output. If Pawdio crashes, sound simply plays
  unprocessed. It never edits PipeWire's configuration, and `pawdioctl recover` undoes everything.

Idle, the tray program uses no measurable CPU. The full Movies chain on 5.1 took about 0.5% of one
core on a Ryzen 9 7950X3D and adds 3 ms, all of it limiter look-ahead.

## Install on Arch Linux

Download the package from the [latest release](https://github.com/dumbgoy88/pawdio/releases/latest) and run
`sudo pacman -U pawdio-*.pkg.tar.zst`, or build it yourself:

```sh
git clone https://github.com/dumbgoy88/pawdio.git
cd pawdio/packaging/arch
makepkg -si
sudo pacman -S --needed lsp-plugins-lv2 calf rnnoise   # optional effects
pawdio
```

Turn on **Settings › Start with Plasma** to have your effects and rules after login.

To avoid two volume icons, right-click the tray arrow, choose **Configure System Tray › Entries** and set
Plasma's **Audio Volume** to *Always hidden*. Do not disable it: it handles the volume keys.

## Use

| On the tray icon | |
|---|---|
| Click | Open or close the mixer |
| Scroll | Change the volume |
| Middle click | Mute |
| Right click | Outputs, profiles, bypass, control center |

On sliders and knobs: Shift for fine steps, double-click to reset, arrow keys work too.
Scripts and key bindings can use [`pawdioctl`](docs/CONFIGURATION.md#command-line).

## Remove

```sh
pawdioctl recover
sudo pacman -R pawdio
```

## Build and test

```sh
cmake -B build -G Ninja && ninja -C build
tests/run.sh             # everything, about 40 seconds
tests/snap.sh /tmp/shots # render every window
```

Tests run against a private PipeWire server with virtual devices. They never touch your real audio.

## More

[What the audio processing really does](docs/AUDIO.md) · [If something sounds wrong](docs/RECOVERY.md) ·
[Configuration](docs/CONFIGURATION.md) · [Architecture](docs/ARCHITECTURE.md) · [Progress and known limits](PROGRESS.md)

GPL-3.0-or-later. Pip and all artwork are original to this project.
