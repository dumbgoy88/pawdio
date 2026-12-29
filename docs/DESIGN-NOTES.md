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

## Regeneration

Run these commands at the repository root with Python 3, Pillow and
librsvg's `rsvg-convert` installed.

```sh
python3 assets/mascot/draw.py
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
