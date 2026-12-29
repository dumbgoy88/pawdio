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
    readonly property color textDim: readable(mix(text, window, 0.24), window, text)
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
    readonly property font font: Qt.application.font
    readonly property var families: Qt.fontFamilies()
    readonly property font fontSmall: Qt.font({
        family: font.family === "Coffee Cow Sans" && families.includes("Coffee Cow Sans Small")
                ? "Coffee Cow Sans Small" : font.family,
        pixelSize: Math.max(11, font.pixelSize - 2)
    })
    readonly property font fontMono: Qt.font({
        family: families.includes("Coffee Cow Mono") ? "Coffee Cow Mono" : "monospace",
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
}
