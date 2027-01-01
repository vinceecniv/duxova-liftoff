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
    readonly property string font: "Google Sans Flex"
    readonly property int quick: 160
    // A warning and no refusal: the choice is that of the user. The installer and the Duxova app have the same rule.
    function weak(text) { return text.length > 0 && (text.length < 8 || (/^\d+$/.test(text) && text.length < 12) || new Set(text).size < 4) }
    readonly property int calm: 320
    // Duxova speaks every language, Dux Shell not yet. Who chose its language knows already.
    function shellNotice(answers) {
        const language = answers.dux_shell?.session?.locale || answers.system?.language, part = language && !L.off.includes("language") ? T.shell(language) : 100
        return part >= 80 ? "" : part > 0 ? T.t("shell_part", part) : T.t("shell_none")
    }
}
