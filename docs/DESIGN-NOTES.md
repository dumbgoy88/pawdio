# Pawdio artwork and control kit

## Palette and edges

`Style` reads the active Qt palette. Coffee Cow supplies cocoa window
`#574338`, button `#6b5141`, well `#392c29`, plum selection `#755369`
and cream lettering `#f7ecda`. On this scheme, regular text on plum
measures 5.62:1 and dim text on buttons measures 4.69:1. Mint, amber and
coral are reserved for level and status. The alternate light scheme uses
darker signal colors.

The raised edge is a square two-pixel rim. Light falls from the top left.
Recessed controls swap the light and dark runs, and small indicators use
one-pixel edges. A thin gold inset marks keyboard focus. The layout unit
is four pixels with eight-pixel padding and a 24-pixel control row.

The default font follows the application. When installed, Coffee Cow Sans
Small and Coffee Cow Mono use the 12 and 16 px strikes with a 14 px base.
If Coffee Cow Mono is absent, the host can set `Style.fixedFont` from
`QFontDatabase::systemFont(QFontDatabase::FixedFont)` for the exact KDE
preference. Standalone QML uses the system monospace alias.

## Window hierarchy

Use one plum title strip for the primary group. Secondary groups use a
bold caption followed by an etched rule. Navigation and profiles each sit
in one recessed well. The gold strip marks the selected row. In Profiles
the green lamp stays beside the profile in use while you inspect another
one. Double-click a row to apply it.

The popup puts Pip beside the output controls. When the application list
is empty, he moves to the quiet space beside the message. In the control
center he sits above a short status plate. His seat switches to the
64 px drawing below 520 px window height. The mixer has room for stream
titles under application names. Both windows keep the percentages in a
fixed-width column.

Balance fills outward from the midpoint. EQ handles show the band's
editable gain including preamp, and a thin stem connects each handle to
the combined filter response at that frequency. The two can differ
substantially for shelves and overlapping filters. On narrow pages the
band controls split into two rows and the channel matrix turns into a
row per speaker.

## Listening room

The floor repeats a translucent plank pattern over the current palette.
The rug uses a 104 × 76 grid at 2×. The cabinets are drawn at 1×, with
the live level in the center of each cone. The colored nameplate marks
the speaker being adjusted. Static wave marks follow the test signal,
including during a full sequence. Pip looks toward the actual cabinet
position as the room changes width. With Pip hidden, headphones mark the
listener position.

## Regeneration

Run these commands at the repository root with Python 3, Pillow and
librsvg's `rsvg-convert` installed.

```sh
python3 assets/mascot/draw.py
python3 assets/mascot/room.py
python3 assets/icons/draw.py
```

Pip uses a 64 × 64 grid. The tail, body, ears, headset and expressions
are separate transparent layers. Keep nearest-neighbor sampling on and
prefer whole multiples of 64 px. The launcher and tray have independent
64-unit and 22-unit vector drawings. The PNG filenames end in their
pixel size. Edit the generators before re-exporting.

## Review

Run `qml6 qml/kit/gallery.qml` for the interactive gallery. Use **States**
for the control matrix, Tab for focus, Shift for fine movement, and
double-click for reset. The gallery is self-contained and uses simulated
levels. [Kit](design/kit.png), [expressions](design/mascot.png) and
[panel sizes](design/tray.png) were captured offscreen with Qt Quick's
software renderer.

Capture the application windows in the private audio sandbox after building.
Putting the mixer and popup last lets the demo streams finish starting.

```sh
out=$(mktemp -d)
SNAP_CONFIG="$PWD/tests/rich.json" tests/snap.sh "$out" \
    devices settings surround effects profiles microphone popup mixer
```

Review the [eight windows](screenshots/) at 1×. Extra samples show
[the idle popup](design/popup-idle.png), [Breeze Light with microphone
controls open](design/popup-light.png) and [the center speaker under
test at minimum size](design/surround-71.png).

Check the control center at 720 × 480, stereo and multichannel outputs,
and a light palette. The software renderer needs a small layer around
each icon to keep paths inside scrolling areas.
