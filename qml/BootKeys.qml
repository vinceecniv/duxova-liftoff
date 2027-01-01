import QtQuick
import QtQuick.Controls.Basic as C

// The key for the boot menu of any make, to look up for another computer.
C.Popup {
    id: root
    anchors.centerIn: C.Overlay.overlay
    width: 480; height: Math.min(600, C.Overlay.overlay ? C.Overlay.overlay.height - 60 : 600)
    padding: 28
    modal: true
    focus: true
    C.Overlay.modal: Rectangle { color: "#99000000" }
    background: Rectangle { radius: 32; color: Look.raised }
    enter: Transition { NumberAnimation { property: "scale"; from: 0.94; to: 1; duration: Look.quick; easing.type: Easing.OutCubic } NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Look.quick } }
    onOpened: { search.text = ""; search.focusNow() }
    contentItem: Item {
        Column {
            id: head
            width: parent.width; spacing: 10
            Words { width: parent.width; text: T.t("keys_title"); weight: 650; font.pixelSize: 24 }
            Words { width: parent.width; text: T.t("keys_more"); color: Look.soft; font.pixelSize: 14; bottomPadding: 4 }
            Entry { id: search; width: parent.width; label: T.t("search"); hint: T.t("search") }
        }
        ListView {
            id: list
            anchors { left: parent.left; right: parent.right; top: head.bottom; topMargin: 8; bottom: foot.top; bottomMargin: 12 }
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: L.bootKeys.filter(m => m.name.toLowerCase().includes(search.text.trim().toLowerCase()))
            C.ScrollBar.vertical: C.ScrollBar { }
            delegate: Item {
                id: line
                required property var modelData
                width: list.width; height: 48
                Words { anchors { left: parent.left; leftMargin: 4; right: caps.left; rightMargin: 8; verticalCenter: parent.verticalCenter } text: line.modelData.name + (line.modelData.kind ? " · " + T.t(line.modelData.kind) : ""); elide: Text.ElideRight; wrapMode: Text.NoWrap }
                Row {
                    id: caps
                    anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
                    spacing: 6
                    Repeater {
                        model: line.modelData.keys
                        Rectangle {
                            required property string modelData
                            width: Math.max(44, cap.implicitWidth + 20); height: 32; radius: 10; color: Look.tint
                            Words { id: cap; anchors.centerIn: parent; text: parent.modelData; weight: 650; font.pixelSize: 14; color: Look.tintInk; wrapMode: Text.NoWrap }
                        }
                    }
                }
            }
        }
        Action { id: foot; anchors { right: parent.right; bottom: parent.bottom } text: T.t("close"); onClicked: root.close() }
    }
}
