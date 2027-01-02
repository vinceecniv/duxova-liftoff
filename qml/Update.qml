import QtQuick

// A newer version of this app: one quiet line in the top bar.
Rectangle {
    id: root
    property bool later: false
    readonly property var update: L.update
    readonly property string step: update.version ? update.state : L.updated ? "done" : ""
    visible: (!!update.version || step === "done") && !later && !(step === "ready" && L.fetched >= 0)  // opening again would stop the download of the ISO
    implicitWidth: row.implicitWidth + 12; implicitHeight: 44
    radius: 22; color: Look.tint
    Timer { interval: 8000; running: root.step === "done"; onTriggered: root.later = true }

    Row {
        id: row
        x: 6; anchors.verticalCenter: parent.verticalCenter
        spacing: 4
        Item {
            width: main.implicitWidth + 20; height: 36
            Row {
                id: main
                anchors.centerIn: parent; spacing: 8
                Symbol { icon: root.step === "failed" ? "warning" : ["ready", "done"].includes(root.step) ? "check" : "download"; color: Look.tintInk; font.pixelSize: 20; anchors.verticalCenter: parent.verticalCenter }
                Words {
                    anchors.verticalCenter: parent.verticalCenter
                    text: root.step === "busy" ? T.t("update_busy").arg(Math.round(root.update.part * 100) + "%") : root.step === "done" ? T.t("update_done").arg(Application.version) : root.step ? T.t("update_" + root.step) : T.t("update_go").arg(root.update.version ?? "")
                    color: Look.tintInk; weight: 600; font.pixelSize: 14; wrapMode: Text.NoWrap
                }
            }
            Tap { radius: 18; enabled: !["busy", "done"].includes(root.step); label: T.t("update_go").arg(root.update.version ?? ""); ink: Look.tintInk; onPressedOn: root.step === "ready" ? L.reopen() : L.fetchUpdate() }
        }
        Item {
            width: 36; height: 36
            visible: root.step !== "busy"
            Symbol { anchors.centerIn: parent; icon: "close"; color: Look.tintInk; font.pixelSize: 18 }
            Tap { radius: 18; label: T.t("later"); ink: Look.tintInk; onPressedOn: root.later = true }
        }
    }
}
