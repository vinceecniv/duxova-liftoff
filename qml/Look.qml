pragma Singleton
import QtQuick

// The colours and sizes of Duxova, in light and dark.
QtObject {
    readonly property bool dark: L.theme ? L.theme === "dark" : Application.styleHints.colorScheme === Qt.Unknown ? L.answers.settings?.theme === "dark" : Application.styleHints.colorScheme === Qt.Dark
    readonly property color surface: dark ? "#141218" : "#fef7ff"
    readonly property color card: dark ? "#211f26" : "#f3edf7"
    readonly property color raised: dark ? "#2b2930" : "#ece6f0"
    readonly property color high: dark ? "#36343b" : "#e6e0e9"
    readonly property color text: dark ? "#e6e0e9" : "#1d1b20"
    readonly property color soft: dark ? "#cac4d0" : "#49454f"
    readonly property color line: dark ? "#49454f" : "#cac4d0"
    readonly property color primary: dark ? "#d0bcff" : "#6750a4"
    readonly property color primaryInk: dark ? "#381e72" : "#ffffff"
    readonly property color tint: dark ? "#4a4458" : "#e8def8"
    readonly property color tintInk: dark ? "#e8def8" : "#1d192b"
    readonly property color hero: dark ? "#4f378b" : "#eaddff"
    readonly property color heroInk: dark ? "#eaddff" : "#21005d"
    readonly property color pink: dark ? "#633b48" : "#ffd8e4"
    readonly property color error: dark ? "#f2b8b5" : "#b3261e"
    readonly property color errorInk: dark ? "#601410" : "#ffffff"
    readonly property string star: "M118.54 71.27A8 8 0 0 1 133.46 71.27L144.66 100.20A16 16 0 0 0 153.80 109.34L182.73 120.54A8 8 0 0 1 182.73 135.46L153.80 146.66A16 16 0 0 0 144.66 155.80L133.46 184.73A8 8 0 0 1 118.54 184.73L107.34 155.80A16 16 0 0 0 98.20 146.66L69.27 135.46A8 8 0 0 1 69.27 120.54L98.20 109.34A16 16 0 0 0 107.34 100.20Z"  // of the logo, 114 wide around 128, 128
    // For what stands beside each other in a list, as in the settings of Dux: [behind, the symbol]
    readonly property var accents: dark
        ? ({ purple: ["#4f378b", "#eaddff"], pink: ["#6b3458", "#ffd8ee"], green: ["#1f4f3a", "#b9efd0"], yellow: ["#5a4300", "#ffdf9e"], orange: ["#71361f", "#ffdbcf"], blue: ["#2f4578", "#dae2ff"], teal: ["#004f56", "#a6eef7"] })
        : ({ purple: ["#ddd2f2", "#664f9f"], pink: ["#edcee9", "#844687"], green: ["#bedfcb", "#006b49"], yellow: ["#f3d2a8", "#805400"], orange: ["#ffccb9", "#974622"], blue: ["#d1d6f4", "#4459a4"], teal: ["#bbdde4", "#006773"] })
    readonly property string font: "Google Sans Flex"
    readonly property int quick: 160
    // A warning and no refusal: the choice is that of the user. The installer and the Duxova app have the same rule.
    function weak(text) { return text.length > 0 && (text.length < 8 || (/^\d+$/.test(text) && text.length < 12) || new Set(text).size < 4) }
    readonly property int calm: 320
    function left(minutes) { return minutes < 1 ? T.t("minute_left") : T.t("minutes_left", minutes) }
    // What happens with a thing that does not come along.
    function without(key) { return T.t(["language", "keyboard", "account"].includes(key) ? "off_asked" : ["wifi", "printers"].includes(key) ? "off_later" : "off_default") }
    // This printer does not come along: it needs a driver, or the account of an office.
    function byHand(printer) { return ["driver", "account"].includes(printer.state) }
    // Duxova speaks every language, Dux Shell not yet. Who chose its language knows already.
    function shellNotice(answers) {
        const language = answers.dux_shell?.session?.locale || answers.system?.language, part = language && !L.off.includes("language") ? T.shell(language) : 100
        return part >= 80 ? "" : part > 0 ? T.t("shell_part", part) : T.t("shell_none")
    }
}
