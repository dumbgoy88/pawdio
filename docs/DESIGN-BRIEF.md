# Design brief — UI kit and mascot (owner: Codex)

Pawdio is a native Qt 6 / QML audio control center for KDE Plasma 6 on Wayland.
Imagine a little utility someone was delighted to find on a Japanese shareware
site in 2001, running on a CDE workstation. The backend is built separately
against the API below, so **the names and properties here are a contract**.
Extra properties are welcome. Removing or renaming any is not.

## Look at these first (read only, never modify)

- `~/CDE_theme/theme/` — the user's own "Coffee Cow Workstation" theme: espresso,
  cream and muted plum with hard Motif bevels. See `README.md`,
  `gallery/05-coffee-cow-render.png`, `gallery/04-workstation.png` and
  `scripts/pixel_art.py`, which is their existing pixel-art approach.
- `~/.local/share/plasma/plasmoids/com.coffeecow.*` — desktop cards.
  `com.coffeecow.fooyin/contents/ui/` has the bevel recipe and `puppy.png`.
- `~/.local/share/plasma/desktoptheme/coffeecow-workstation/`,
  `~/.local/share/icons/CoffeeCowWorkstation/`,
  `~/.local/share/color-schemes/CoffeeCowWorkstation.colors`.

Fonts there are Coffee Cow Sans / Sans Small / Mono (bitmap-derived, crisp at
their native sizes). Use the application font as the default and use Coffee Cow
Mono only when installed (`Qt.fontFamilies()`), falling back to the KDE fixed font.

## Avoid

SaaS dashboards, big radii, large empty cards, glass, neon, gradients for their
own sake, oversized type, emoji as icons, pink everywhere. Cuteness comes from
character and craft. Text must stay legible (WCAG AA for body text).

## Deliverable 1: `qml/kit/` (module `Pawdio.Kit`)

Plain QML importing only QtQuick, QtQuick.Layouts, QtQuick.Templates and
QtQuick.Shapes. No Kirigami, no QtQuick.Controls styles. Each control has hover,
pressed, disabled and keyboard-focus states, and `Accessible` roles and names.

- `Style.qml` (singleton). Colours come from `SystemPalette`, so another KDE scheme
  also works, and look exactly right under Coffee Cow. Properties: `window`,
  `raised`, `sunken`, `text`, `textDim`, `accent` (plum), `accentText`, `gold`,
  `good`, `warn`, `bad`, `bevelLight`, `bevelDark`, `outline`; `font`, `fontSmall`,
  `fontMono`, `fontBold` (font values); `gap` (4), `pad` (8), `row` (24, control height);
  `property bool reducedMotion`, `property bool showMascot`.
- `PawFrame` — `title`, `sunken` (bool), `flat`, default content, padding.
- `PawButton` — `text`, `iconName`, `checkable`, `checked`, `compact`, `tip`, `clicked()`.
- `PawCheck` — `text`, `checked`, `toggled()`. `PawLed` — `on`, `color`, `tip`.
- `PawSlider` — `from`, `to`, `value`, `stepSize`, `defaultValue` (double-click resets),
  `vertical`, `muted`, `markAt` (tick such as 100%), `level` (optional live meter 0..1 drawn in
  the groove, -1 = none), `moved(real value)`. The wheel steps; Shift = fine. **Never emit
  `moved` for programmatic value changes, and never fight the user while they drag**
  (external `value` updates are ignored until release).
- `PawKnob` — like PawSlider plus `label`, `suffix`, `decimals`.
- `PawCombo` — `model` (array of `{text, value, icon?, enabled?}`), `value`, `activated(value)`,
  `placeholder`, `tip`. Its popup must work inside a small layer-shell window
  (use `popupType: Popup.Window` where available).
- `PawField` — text field: `text`, `placeholder`, `accepted()`, `edited(string)`.
- `PawNumber` — compact numeric entry: `value`, `from`, `to`, `decimals`, `suffix`, `moved(real)`.
- `PawMeter` — vintage segmented VU: `level` (0..1), `peak` (0..1), `clip` (bool), `vertical`,
  `segments`. Cheap: repaint only when a lit segment changes.
- `PawTabs` — `model` (array of `{text, icon}`), `currentIndex`, `vertical`.
- `PawIcon` — `name`, `size`, `color`: small monochrome pixel/vector icons, bundled. At least:
  speaker, speaker-mute, headphones, hdmi, usb, bluetooth, mic, mic-mute, eq, surround, rack,
  profile, settings, pin, unpin, expand, collapse, up, down, close, reset, search, play, stop,
  link, unlink, bypass, plus, minus, save, import, export, trash, undo, info, warning, app,
  route, star, star-off, more, window, paw.
- `PawTip` — tooltip. `PawScroll` — scroll area with Motif scrollbar. `PawSeparator`. `PawLabel`
  (`dim`, `mono`, `small`, `bold`).
- `Mascot` — `mood`: `idle | listening | bliss | muted | sleepy | excited | tilt | worried | headset`;
  `lookAngle` (degrees, 0 = up/front, clockwise; NaN = no target): head/eyes turn that way;
  `animated` (bool: when false or `Style.reducedMotion`, **no timers run at all**); `size` in px.
  Blink, ear twitch, head bob, tail wag: infrequent and tiny. Animations must stop when
  the item is not visible or its window is hidden.
- `gallery.qml` — shows every control in every state and every mood, runnable with
  `qml6` or `qmlscene6`, for review screenshots.

## Deliverable 2: the dog

An original, wholesome, all-ages chibi kemono puppy boy: oversized studio
headphones, fluffy ears, tiny face with a cute muzzle, tufts of fur, a slightly
mischievous little smile, a collar with an audio-themed tag. Cream and warm brown,
with a plum/gold accent from the theme. Head-and-shoulders bust, or a small seated
puppy; dressed simply if dressed at all, in the manner of a children's mascot.
He must look hand-designed: strong silhouette, considered proportions, clean
clusters, and he should read at 32 px. Spend most of your effort here and iterate by
rendering at 1x and 4x and critiquing the result. Bespoke pixel art drawn at a
native size (e.g. 64 and 96 px, integer-scaled with `smooth: false`) suits the
theme; keep editable sources in `assets/mascot/`. For the speaker screen he sits in
the middle of the layout seen from the front, turning toward `lookAngle`.

## Deliverable 3: icons

- `assets/tray/pawdio-tray-{normal,low,high,muted,none}.svg` — a simplified dog head in
  headphones, purpose-drawn for 16/22/24/32 px, legible on light **and** dark panels
  (use an outline). Not a shrunken mascot. The states must differ by silhouette, not
  only colour. Also export PNGs at 16, 22, 24, 32, 44, 48, 64.
- `assets/icons/pawdio.svg` plus PNGs 16–256 — the application icon.
