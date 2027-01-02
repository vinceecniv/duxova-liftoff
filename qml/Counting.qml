import QtQuick
import QtQuick.Controls.Basic as C

// What is counted, in full, and the switch.
C.Popup {
    id: root
    readonly property var said: L.message("opened")
    // For people: "nl" is sent, and "Nederlands" is shown. Qt calls these two after a country.
    readonly property string language: ({ en: "English", es: "Español" })[said.language] ?? large(Qt.locale(said.language).nativeLanguageName)
    function large(text) { return text.charAt(0).toUpperCase() + text.slice(1) }
    parent: C.Overlay.overlay
    x: parent ? Math.round((parent.width - width) / 2) : 0; y: parent ? Math.round((parent.height - height) / 2) : 0  // centerIn keeps a high one at the top
    width: 560
    scale: parent ? Math.min(1, (parent.height - 24) / height) : 1  // long languages in a low window
    padding: 32
    modal: true
    focus: true
    C.Overlay.modal: Rectangle { color: "#99000000" }
    background: Rectangle { radius: 32; color: Look.raised }
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Look.quick } }
    onOpened: close.forceActiveFocus()
    contentItem: Column {
        spacing: 18
        Item {
            width: parent.width; height: Math.max(title.height, toggle.height)
            Words { id: title; anchors { left: parent.left; right: toggle.left; rightMargin: 16; verticalCenter: parent.verticalCenter } text: T.t("count"); weight: 650; font.pixelSize: 24 }
            Toggle { id: toggle; anchors { right: parent.right; verticalCenter: parent.verticalCenter } on: L.counting; label: T.t("count"); onToggled: on => L.counting = on }
        }
        Words { width: parent.width; text: T.t("count_more"); color: Look.soft }
        Column {
            width: parent.width; spacing: 12
            opacity: L.counting ? 1 : 0.5
            Repeater {
                model: [{ icon: "apps", text: "count_opened" }, { icon: "usb", text: "count_made" }, { icon: "desktop_windows", text: "count_started" }]
                Row {
                    id: line
                    required property var modelData
                    width: parent.width; spacing: 14
                    Symbol { icon: line.modelData.icon; filled: true; color: Look.primary; font.pixelSize: 22 }
                    Words { width: parent.width - 36; topPadding: 1; text: T.t(line.modelData.text); weight: 500 }
                }
            }
        }
        Column {
            width: parent.width; spacing: 3
            Words { width: parent.width; color: Look.soft; font.pixelSize: 14; text: T.t("count_with", "").trim() }
            Words { width: parent.width; weight: 600; font.pixelSize: 14; text: [root.large(root.said.system), root.language, root.said.version].join(" · ") }
        }
        Row {
            width: parent.width; spacing: 12
            Symbol { icon: "shield"; filled: true; color: Look.primary; font.pixelSize: 22 }
            Words { width: parent.width - 34; text: T.t("count_never"); font.pixelSize: 14 }
        }
        Action { id: close; anchors.right: parent.right; text: T.t("close"); onClicked: root.close() }
    }
}
