import QtQuick
import QtQuick.Controls.Basic as C

// The one question: a drive is emptied.
C.Popup {
    id: root
    readonly property var drive: L.drives.find(d => d.device === L.drive)
    anchors.centerIn: C.Overlay.overlay
    width: 480
    padding: 28
    modal: true
    focus: true
    C.Overlay.modal: Rectangle { color: "#99000000" }
    background: Rectangle { radius: 32; color: Look.raised }
    enter: Transition { NumberAnimation { property: "scale"; from: 0.94; to: 1; duration: Look.quick; easing.type: Easing.OutCubic } NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Look.quick } }
    onOpened: no.forceActiveFocus()
    // The stick left: then there is nothing to confirm.
    onDriveChanged: if (!drive) close()
    contentItem: Column {
        spacing: 16
        Symbol { icon: "usb"; filled: true; color: Look.primary; font.pixelSize: 36 }
        Words { width: parent.width; text: T.t("erase", root.drive?.name ?? ""); weight: 650; font.pixelSize: 24 }
        Words { width: parent.width; color: Look.soft; text: root.drive ? T.t("erase_more", [L.sizeText(root.drive.size), ...root.drive.labels].join(", ")) : "" }
        Row {
            width: parent.width; spacing: 12
            visible: !L.plain && !L.off.includes("wifi") && (L.answers.wifi ?? []).some(n => n.take && n.security !== "open")
            Symbol { icon: "key"; font.pixelSize: 20 }
            Words { width: parent.width - 32; font.pixelSize: 14; color: Look.soft; text: T.t("wifi_on_stick") }
        }
        Row {
            anchors.right: parent.right; spacing: 8; topPadding: 8
            Action { id: no; kind: "plain"; text: T.t("cancel"); onClicked: root.close() }
            Action { text: T.t("erase_make"); onClicked: { root.close(); L.start() } }
        }
    }
}
