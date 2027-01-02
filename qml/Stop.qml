import QtQuick
import QtQuick.Controls.Basic as C

// Before the work is broken off. It goes on behind this question, and when it ends there is nothing left to ask.
C.Popup {
    id: root
    readonly property bool busy: ["preparing", "downloading", "writing", "verifying"].includes(L.state)
    anchors.centerIn: C.Overlay.overlay
    width: 480
    padding: 28
    modal: true
    focus: true
    C.Overlay.modal: Rectangle { color: "#99000000" }
    background: Rectangle { radius: 32; color: Look.raised }
    enter: Transition { NumberAnimation { property: "scale"; from: 0.94; to: 1; duration: Look.quick; easing.type: Easing.OutCubic } NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Look.quick } }
    onOpened: no.forceActiveFocus()
    onBusyChanged: if (!busy) close()
    contentItem: Column {
        spacing: 16
        Symbol { icon: "warning"; filled: true; color: Look.error; font.pixelSize: 36 }
        Words { width: parent.width; text: T.t("stop_title"); weight: 650; font.pixelSize: 24 }
        Words { width: parent.width; color: Look.soft; text: T.t(({ downloading: "stop_downloading", writing: "stop_writing", verifying: "stop_verifying" })[L.state] ?? "stop_preparing") }
        Row {
            anchors.right: parent.right; spacing: 8; topPadding: 8
            Action { kind: "plain"; text: T.t("stop"); onClicked: { root.close(); L.cancel() } }
            Action { id: no; text: T.t("stop_not"); onClicked: root.close() }
        }
    }
}
