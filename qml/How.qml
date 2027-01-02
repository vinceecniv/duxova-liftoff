import QtQuick
import QtQuick.Controls.Basic as C

// What this is, for who never installed a system.
C.Popup {
    id: root
    parent: C.Overlay.overlay
    x: parent ? Math.round((parent.width - width) / 2) : 0; y: parent ? Math.round((parent.height - height) / 2) : 0  // centerIn keeps a high one at the top
    width: 620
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
        Words { width: parent.width; text: T.t("how"); weight: 650; font.pixelSize: 26 }
        Repeater {
            model: L.plain ? ["how_2", "how_3"] : ["how_1", "how_2", "how_3"]
            Row {
                id: step
                required property string modelData
                required property int index
                width: parent.width; spacing: 16
                Rectangle { width: 32; height: 32; radius: 16; color: Look.tint; Words { anchors.centerIn: parent; text: step.index + 1; weight: 700; color: Look.tintInk } }
                Column {
                    width: parent.width - 48; spacing: 3; topPadding: 5
                    Words { width: parent.width; text: T.t(step.modelData); weight: 600; font.pixelSize: 16 }
                    Words { width: parent.width; text: T.t(step.modelData + "_more"); color: Look.soft; font.pixelSize: 14 }
                }
            }
        }
        Row {
            width: parent.width; spacing: 12
            Repeater {
                model: [{ icon: "usb", text: "how_usb" }, { icon: "deployed_code", text: "how_iso" }]
                Rectangle {
                    id: kind
                    required property var modelData
                    width: (parent.width - 12) / 2; height: Math.max(...parent.children.map(c => c.need ?? 0))
                    readonly property real need: about.height + 32
                    radius: 22; color: Look.high
                    Column {
                        id: about
                        x: 18; y: 16; width: parent.width - 36; spacing: 4
                        Row {
                            spacing: 8; bottomPadding: 2
                            Symbol { icon: kind.modelData.icon; filled: true; color: Look.primary; font.pixelSize: 22; anchors.verticalCenter: name.verticalCenter }
                            Words { id: name; text: T.t(kind.modelData.text); weight: 600; wrapMode: Text.NoWrap }
                        }
                        Words { width: parent.width; text: T.t(kind.modelData.text + "_more"); color: Look.soft; font.pixelSize: 14 }
                    }
                }
            }
        }
        Row {
            width: parent.width; spacing: 12
            Symbol { y: Math.round((files.height / Math.max(1, files.lineCount) - height) / 2); icon: "folder"; filled: true; color: Look.primary; font.pixelSize: 22 }
            Words { id: files; width: parent.width - 34; text: T.t("how_files"); font.pixelSize: 14; color: Look.soft }
        }
        Action { id: close; anchors.right: parent.right; text: T.t("understood"); onClicked: root.close() }
    }
}
