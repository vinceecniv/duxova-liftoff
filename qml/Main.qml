import QtQuick
import QtQuick.Controls.Basic as C
import QtQuick.Dialogs

C.ApplicationWindow {
    id: window
    width: 1120; height: 740
    minimumWidth: 940; minimumHeight: 660
    visible: true
    title: L.name
    color: Look.surface

    property string mode: "simple"  // plain, simple or fine
    onModeChanged: L.plain = mode === "plain"
    // For the pictures and the tests.
    property string show: ""
    onShowChanged: { if (show === "plain") mode = show; if (show.startsWith("fine-")) { mode = "fine"; fineView.section = show.slice(5) } if (show.startsWith("confirm")) confirm.open(); if (show === "confirm-passwords" || show === "confirm-two") confirm.passwords = true; if (show === "confirm-two") confirm.same = false; if (show === "confirm-weak") { confirm.passwords = true; L.password = L.passphrase = "kat" } if (show.startsWith("ahead-")) work.ahead.at = Number(show.slice(6)); if (show === "off") for (const key of ["language", "wifi", "screens", "theme"]) L.take(key, false); if (show === "how") simpleView.how.open(); if (show === "keys") work.keys.open(); if (show === "restart") work.restart.open() }

    function begin() {
        if (L.drive === "image") saveAs.open(); else confirm.open()
    }

    FileDialog {
        id: saveAs
        fileMode: FileDialog.SaveFile
        defaultSuffix: "iso"
        nameFilters: ["ISO (*.iso)"]
        selectedFile: "file:Duxova-" + T.t("mine") + ".iso"
        onAccepted: L.start(selectedFile)
    }

    Item {
        anchors.fill: parent
        visible: opacity > 0
        opacity: L.state === "home" ? 1 : 0
        enabled: L.state === "home"
        Behavior on opacity { NumberAnimation { duration: Look.calm } }

        Item {
            id: top
            x: 24; width: parent.width - 48; height: 76
            Image { id: logo; anchors.verticalCenter: parent.verticalCenter; source: Look.dark ? "qrc:/assets/logo-dark.svg" : "qrc:/assets/logo-light.svg"; sourceSize: Qt.size(36, 36) }
            Words { anchors { left: logo.right; leftMargin: 12; verticalCenter: parent.verticalCenter } text: L.name; weight: 650; font.pixelSize: 20 }
            Update { anchors { right: modes.left; rightMargin: 12; verticalCenter: parent.verticalCenter } }
            Segments {
                id: modes
                anchors { right: parent.right; verticalCenter: parent.verticalCenter }
                options: [{ value: "plain", text: T.t("plain") }, { value: "simple", text: T.t("simple") }, { value: "fine", text: T.t("fine") }]
                value: window.mode
                onChosen: value => window.mode = value
            }
        }
        Simple {
            id: simpleView
            anchors { left: parent.left; right: parent.right; top: top.bottom; bottom: bar.top; leftMargin: 24; rightMargin: 24; bottomMargin: 16 }
            visible: window.mode !== "fine"
            onOtherLanguage: { fineView.section = "system"; window.mode = "fine" }
        }
        Fine {
            id: fineView
            anchors { left: parent.left; right: parent.right; top: top.bottom; bottom: bar.top; leftMargin: 24; rightMargin: 24; bottomMargin: 16 }
            visible: window.mode === "fine"
        }
        Bar {
            id: bar
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 24 }
            onGo: window.begin()
        }
    }
    Work {
        id: work
        anchors.fill: parent
        visible: opacity > 0
        opacity: L.state !== "home" ? 1 : 0
        enabled: L.state !== "home"
        Behavior on opacity { NumberAnimation { duration: Look.calm } }
    }
    Confirm { id: confirm }

    onClosing: close => { if (["writing", "verifying", "downloading", "preparing"].includes(L.state)) { close.accepted = false; L.cancel() } }
}
