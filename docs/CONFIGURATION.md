# Configuration

Pawdio writes only these files. None is in PipeWire's or Plasma's directories.

| File | Contents |
|---|---|
| `~/.config/pawdio/config.json` | All settings, application rules, profiles |
| `~/.config/pawdio/engine.json` | What the engine last ran, so it can resume by itself |
| `~/.config/autostart/org.pawdio.Pawdio.desktop` | Only when "Start with Plasma" is on |

`config.json` sections: `settings`, `devices` (names, favourites, limits), `apps` (volume, mute, output,
processing, pinned, hidden, name), `aliases` ("Same as…"), `processing` (per output and input),
`profiles`, `rules`, `eqPresets`. Quit Pawdio before editing it by hand.

Processing belongs to an output device: each keeps its own profile, effects and speaker settings.

## Profiles and rules

A profile always contains surround and effects. It can also store the output, microphone, volume,
application rules, microphone effects and speaker adjustments.

1. The first enabled rule that fits wins; order them with the arrows.
2. A rule acts when it *becomes* the first match. A profile you choose yourself stays until then.
3. When no rule fits any more, the profile from before returns, unless you chose one meanwhile.
4. A profile chosen by a rule may lower the volume but never raises it.

## Visualizer button

Pawdio looks through the application menu for MilkDrop, projectM or another music visualizer, in that
order, and starts it the way the menu would. Wine programs work if they have a menu entry. Choose
another one, or no button, in Settings › Mixer. Without a visualizer there is no button.

## Shortcuts

Actions are registered without keys, because Plasma owns the media keys. Assign them in
System Settings › Keyboard › Shortcuts › Pawdio. "Push to talk" unmutes the microphone while held.

## Command line

`pawdioctl help` lists everything. Examples:

```sh
pawdioctl volume +5
pawdioctl app firefox 40
pawdioctl profile "Late Night"
pawdioctl surround cinema
pawdioctl bypass
pawdioctl status        # JSON
```
