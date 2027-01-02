import QtQuick
import QtQuick.Controls.Basic as C

// What to expect of each printer, before somebody finds out in the new system.
C.Popup {
    id: root
    readonly property var all: L.answers.printers ?? []
    parent: C.Overlay.overlay
    x: parent ? Math.round((parent.width - width) / 2) : 0; y: parent ? Math.round((parent.height - height) / 2) : 0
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
        Words { width: parent.width; text: T.t("printers"); weight: 650; font.pixelSize: 26 }
        Words { width: parent.width; text: T.t("printers_about"); color: Look.soft }
        Flickable {
            width: parent.width; height: Math.min(lines.height, 260)
            contentHeight: lines.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            C.ScrollBar.vertical: C.ScrollBar { }
            Column {
                id: lines
                width: parent.width; spacing: 4
                Repeater {
                    model: root.all
                    Rectangle {
                        id: one
                        required property var modelData
                        required property int index
                        readonly property bool self: Look.byHand(modelData)
                        width: parent.width; height: said.height + 24
                        topLeftRadius: index === 0 ? 18 : 6; topRightRadius: topLeftRadius
                        bottomLeftRadius: index === root.all.length - 1 ? 18 : 6; bottomRightRadius: bottomLeftRadius
                        color: Look.high
                        Symbol { id: sign; x: 18; anchors.verticalCenter: parent.verticalCenter; icon: one.self ? "build" : one.modelData.state === "ready" ? "check_circle" : "schedule"; filled: true; font.pixelSize: 22; color: one.self ? Look.soft : Look.primary }
                        Column {
                            id: said
                            anchors { left: sign.right; leftMargin: 14; right: parent.right; rightMargin: 18; verticalCenter: parent.verticalCenter }
                            spacing: 1
                            Words { width: parent.width; text: one.modelData.name; weight: 600; elide: Text.ElideRight; wrapMode: Text.NoWrap }
                            Words { width: parent.width; text: T.t("printer_" + one.modelData.state); color: Look.soft; font.pixelSize: 13 }
                        }
                    }
                }
            }
        }
        Row {
            width: parent.width; spacing: 12
            Symbol { y: Math.round((tip.height / Math.max(1, tip.lineCount) - height) / 2); icon: "info"; filled: true; color: Look.primary; font.pixelSize: 22 }
            Words { id: tip; width: parent.width - 34; text: T.t("printers_tip"); font.pixelSize: 14; color: Look.soft }
        }
        Action { id: close; anchors.right: parent.right; text: T.t("understood"); onClicked: root.close() }
    }
}
