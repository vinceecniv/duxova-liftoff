import QtQuick

// A newer version of this app: one quiet line in the top bar.
Rectangle {
    id: root
    property bool later: false
    readonly property var update: L.update
    readonly property string step: update.state ?? ""
    visible: !!update.version && !later && !(step === "ready" && L.fetched >= 0)  // opening again would stop the download of the ISO
    implicitWidth: row.implicitWidth + 12; implicitHeight: 44
    radius: 22; color: Look.tint

    Row {
        id: row
        x: 6; anchors.verticalCenter: parent.verticalCenter
        spacing: 4
        Item {
            width: main.implicitWidth + 20; height: 36
            Row {
                id: main
                anchors.centerIn: parent; spacing: 8
                Symbol { icon: root.step === "failed" ? "warning" : root.step === "ready" ? "check" : "download"; color: Look.tintInk; font.pixelSize: 20; anchors.verticalCenter: parent.verticalCenter }
                Words {
                    anchors.verticalCenter: parent.verticalCenter
                    text: root.step === "busy" ? T.t("update_busy").arg(Math.round(root.update.part * 100) + "%") : root.step ? T.t("update_" + root.step) : T.t("update_go").arg(root.update.version ?? "")
                    color: Look.tintInk; weight: 600; font.pixelSize: 14; wrapMode: Text.NoWrap
                }
            }
            Tap { radius: 18; enabled: root.step !== "busy"; label: T.t("update_go").arg(root.update.version ?? ""); ink: Look.tintInk; onPressedOn: root.step === "ready" ? L.reopen() : L.fetchUpdate() }
        }
        Item {
            width: 36; height: 36
            visible: root.step !== "busy"
            Symbol { anchors.centerIn: parent; icon: "close"; color: Look.tintInk; font.pixelSize: 18 }
            Tap { radius: 18; label: T.t("later"); ink: Look.tintInk; onPressedOn: root.later = true }
        }
    }
}
