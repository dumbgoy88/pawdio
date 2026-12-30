pragma Singleton
import QtQuick

QtObject {
    property bool reducedMotion: false
    property bool showMascot: true

    readonly property int gap: 4
    readonly property int pad: 8
    readonly property int row: 24
    readonly property SystemPalette scheme: SystemPalette { colorGroup: SystemPalette.Active }
    readonly property color window: scheme.window
    readonly property color raised: scheme.button
    readonly property color sunken: scheme.base
    readonly property color text: scheme.windowText
    readonly property color textDim: readable(mix(text, window, 0.18), raised, text)
    readonly property color accent: scheme.highlight
    readonly property color accentText: readable(scheme.highlightedText, accent, text)
    readonly property bool dark: luminance(window) < luminance(text)
    readonly property color gold: dark ? "#f2d3a2" : "#794811"
    readonly property color good: dark ? "#a5d1ad" : "#206033"
    readonly property color warn: dark ? "#e2bf84" : "#884506"
    readonly property color bad: dark ? "#f0a39b" : "#a52c22"
    readonly property color bevelLight: mix(raised, "#fff9eb", dark ? 0.47 : 0.9)
    readonly property color bevelDark: mix(raised, "#130e10", dark ? 0.74 : 0.48)
    readonly property color outline: mix(sunken, "#130e10", dark ? 0.57 : 0.76)
    readonly property color hover: mix(raised, text, 0.075)
    readonly property FontMetrics applicationMetrics: FontMetrics {}
    readonly property font font: applicationMetrics.font
    readonly property var families: Qt.fontFamilies()
    readonly property font fontSmall: Qt.font({
        family: font.family === "Coffee Cow Sans" && families.includes("Coffee Cow Sans Small")
                ? "Coffee Cow Sans Small" : font.family,
        pixelSize: Math.max(11, font.pixelSize - 2)
    })
    property font fixedFont: Qt.font({family: "monospace", pixelSize: Math.max(12, font.pixelSize)})
    readonly property font fontMono: !families.includes("Coffee Cow Mono") ? fixedFont : Qt.font({
        family: "Coffee Cow Mono",
        pixelSize: Math.max(12, font.pixelSize + 2)
    })
    readonly property font fontBold: Qt.font({family: font.family, pixelSize: font.pixelSize, bold: true})

    function mix(a: color, b: color, t: real): color {
        return Qt.rgba(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t, 1)
    }
    function linear(v: real): real {
        return v < 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)
    }
    function luminance(c: color): real {
        return 0.2126 * linear(c.r) + 0.7152 * linear(c.g) + 0.0722 * linear(c.b)
    }
    function readable(ink: color, paper: color, fallback: color): color {
        const l = luminance(paper) + 0.05
        for (let c of [ink, fallback]) {
            const ratio = (luminance(c) + 0.05) / l
            if (ratio >= 4.5 || ratio <= 1 / 4.5)
                return c
        }
        return l > 0.179 ? "black" : "white"
    }

    // Sixteen-unit masters, with open counters at panel size.
    readonly property var paths: ({
        "speaker": "M1 6H4L8 3V13L4 10H1Z M11 6Q13 8 11 10M13 4Q17 8 13 12",
        "speaker-mute": "M1 6H4L8 3V13L4 10H1Z M11 6L15 10M15 6L11 10",
        "headphones": "M2 10V8C2 0 14 0 14 8V10M2 8H5V13H2ZM11 8H14V13H11Z",
        "hdmi": "M1 5H15V9L12 12H4L1 9ZM5 8H11",
        "usb": "M8 14V2L6 4M8 2L10 4M8 10L3 7V5M8 12L13 9V7M2 5H4M12 6H14V7H12Z",
        "bluetooth": "M4 4L12 11L8 14V2L12 5L4 12",
        "mic": "M6 4A2 2 0 0 1 10 4V8A2 2 0 0 1 6 8ZM3 7Q3 12 8 12T13 7M8 12V15",
        "mic-mute": "M6 4A2 2 0 0 1 10 4V6M3 7Q3 12 8 12L10 12M8 12V15M2 2L14 14",
        "eq": "M3 2V5M3 8V14M1 6H5M8 2V9M8 12V14M6 10H10M13 2V4M13 7V14M11 5H15",
        "surround": "M5 3Q-2 8 5 13M11 3Q18 8 11 13M6 6Q3 8 6 10M10 6Q13 8 10 10M8 8h.1",
        "rack": "M2 2H14V14H2ZM2 6H14M2 10H14M4 4h1M4 8h1M4 12h1",
        "profile": "M5 5A3 3 0 1 0 11 5A3 3 0 1 0 5 5M2 14Q3 10 8 10T14 14Z",
        "settings": "M5 4L5 2H10L11 4L14 5V10L12 11L10 14H6L5 12L2 11V6ZM6 8A2 2 0 1 0 10 8A2 2 0 1 0 6 8",
        "pin": "M7 2L14 9M9 4L5 7H3L9 13V11L12 7M6 10L2 14",
        "unpin": "M7 2L14 9M9 4L7 6M12 7L10 9M6 10L2 14M2 2L14 14",
        "expand": "M2 6V2H6M10 2H14V6M2 10V14H6M10 14H14V10",
        "collapse": "M2 6H6V2M10 2V6H14M2 10H6V14M10 14V10H14",
        "up": "M2 11L8 4L14 11Z", "down": "M2 5L8 12L14 5Z",
        "close": "M3 3L13 13M3 13L13 3", "check": "M2 8L6 12L14 4",
        "reset": "M3 6A5.5 5.5 0 1 1 3 11M2 2V6H6",
        "search": "M11 7A4.5 4.5 0 1 0 2 7A4.5 4.5 0 1 0 11 7M10 10L14 14",
        "play": "M4 2L14 8L4 14Z", "stop": "M3 3H13V13H3Z",
        "link": "M7 5L9 3Q13 0 14 5L11 9M9 11L7 13Q3 16 2 11L5 7M6 10L10 6",
        "unlink": "M8 4L10 2Q14 1 14 5L12 7M8 12L6 14Q2 15 2 11L4 9M2 2L14 14",
        "bypass": "M5 4A5.5 5.5 0 1 0 11 4M8 1V8",
        "plus": "M2 8H14M8 2V14", "minus": "M2 8H14",
        "save": "M2 2H11L14 5V14H2ZM5 2V6H10V2M5 14V9H11V14",
        "import": "M8 2V10M4 6L8 10L12 6M2 10V14H14V10",
        "export": "M8 10V2M4 6L8 2L12 6M2 10V14H14V10",
        "trash": "M2 4H14M6 4V2H10V4M4 6L5 14H11L12 6M8 7V11",
        "undo": "M6 3L2 7L6 11M2 7H10Q14 7 14 13",
        "info": "M14 8A6 6 0 1 0 2 8A6 6 0 1 0 14 8M8 5h.1M8 8V11",
        "warning": "M8 2L15 14H1ZM8 7V9M8 12h.1",
        "app": "M2 2H7V7H2ZM9 2H14V7H9ZM2 9H7V14H2ZM9 9H14V14H9Z",
        "route": "M2 8H5L8 4H14M5 8L8 12H14M12 2L14 4L12 6M12 10L14 12L12 14",
        "star": "M8 1L10 6H15L11 9L12 15L8 12L4 15L5 9L1 6H6Z",
        "star-off": "M8 2L10 6H15L11 9L12 14L8 12L4 14L5 9L1 6H6Z",
        "more": "M1 7H4V10H1ZM6.5 7H9.5V10H6.5ZM12 7H15V10H12Z",
        "swirl": "M8 8Q9 6 10.5 8Q10.5 11 7.5 11Q4.5 10.5 4.5 7Q5.5 3 9.5 3Q14.5 4 14 9Q13 14 7 14Q2 13 1.5 8",
        "window": "M2 3H14V13H2ZM2 6H14",
        "paw": "M3 12Q8 3 13 12Q14 16 8 14Q2 16 3 12ZM1 8Q-1 3 3 5Q6 9 1 8ZM5 6Q2 1 6 1Q9 4 5 6ZM11 6Q14 1 10 1Q7 4 11 6ZM15 8Q17 3 13 5Q10 9 15 8Z"
    })
}
