import QtQuick
import QtQuick.Controls.Basic as C

// Before the computer restarts: save your work. And what to do when it cannot start from the drive by itself.
C.Popup {
    id: root
    readonly property bool failed: L.starting === "failed"
    readonly property bool busy: L.starting === "busy"
    anchors.centerIn: C.Overlay.overlay
    width: 480
    padding: 28
    modal: true
    focus: true
    closePolicy: busy ? C.Popup.NoAutoClose : C.Popup.CloseOnEscape | C.Popup.CloseOnPressOutside
    C.Overlay.modal: Rectangle { color: "#99000000" }
    background: Rectangle { radius: 32; color: Look.raised }
    enter: Transition { NumberAnimation { property: "scale"; from: 0.94; to: 1; duration: Look.quick; easing.type: Easing.OutCubic } NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Look.quick } }
    onOpened: no.forceActiveFocus()
    contentItem: Column {
        spacing: 16
        Symbol { visible: root.failed; icon: "warning"; filled: true; color: Look.error; font.pixelSize: 36 }
        Rocket { visible: !root.failed; single: true; width: 40 }
        Words { width: parent.width; text: T.t(root.failed ? "start_failed" : "start_title"); weight: 650; font.pixelSize: 24 }
        Words { width: parent.width; color: Look.soft; text: T.t(root.failed ? "start_failed_more" : "start_more") }
        Row {
            anchors.right: parent.right; spacing: 8; topPadding: 8
            Action { id: no; kind: "plain"; enabled: !root.busy; text: T.t(root.failed ? "close" : "cancel"); onClicked: root.close() }
            Action { enabled: !root.busy; text: T.t(root.failed ? "restart" : "start_go"); onClicked: root.failed ? L.restart() : L.startFromDrive() }
        }
    }
}
