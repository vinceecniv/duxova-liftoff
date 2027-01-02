import QtQuick
import QtQuick.Controls.Basic as C
import QtQuick.Dialogs

C.ApplicationWindow {
    id: window
    width: 1120; height: 740
    minimumWidth: 940; minimumHeight: 660
    visible: true
    title: L.name
    flags: Qt.Window | Qt.FramelessWindowHint  // the title bar is ours, on every system
    color: Look.surface

    property string mode: "simple"  // plain, simple or fine
    onModeChanged: { L.plain = mode === "plain"; L.mode = mode }
    // Not at once: first everybody can see that it counts, and turn that off.
    Timer { interval: 15000; running: L.counts && window.active && !L.looking; onTriggered: L.opened() }
    // For the pictures and the tests.
    property string show: ""
    onShowChanged: { if (show.startsWith("plain")) mode = "plain"; if (show.startsWith("fine-")) { mode = "fine"; fineView.section = show.slice(5) } if (show.startsWith("confirm")) confirm.open(); if (show === "confirm-passwords" || show === "confirm-two") confirm.passwords = true; if (show === "confirm-two") confirm.same = false; if (show === "confirm-weak") { confirm.passwords = true; L.password = L.passphrase = "kat" } if (show.startsWith("ahead-")) work.ahead.at = Number(show.slice(6)); if (show === "off") for (const key of ["language", "wifi", "screens", "theme"]) L.take(key, false); if (["about", "about-text"].includes(show)) about.open(); if (show === "about-text") about.read(about.parts[1]); if (show === "about-printers") simpleView.printers.open(); if (show === "counting") counting.open(); if (show === "how") simpleView.how.open(); if (show === "keys") work.keys.open(); if (show === "restart") work.restart.open(); if (show === "stop") work.stop.open() }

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

    // Under everything, so only the empty part of the top moves the window.
    MouseArea { width: parent.width; height: 76; onPressed: window.startSystemMove(); onDoubleClicked: frame.turn() }
    Item {
        anchors.fill: parent
        visible: opacity > 0
        opacity: L.state === "home" ? 1 : 0
        enabled: L.state === "home"
        Behavior on opacity { NumberAnimation { duration: Look.calm } }

        Item {
            id: top
            x: 24; width: parent.width - 48; height: 76
            // Opens what this app is: its version, its website and its licences.
            Item {
                id: brand
                x: -8; anchors.verticalCenter: parent.verticalCenter
                width: name.visible ? name.x + name.implicitWidth + 14 : 52; height: 52
                Image { id: logo; x: 8; anchors.verticalCenter: parent.verticalCenter; source: Look.dark ? "qrc:/assets/logo-dark.svg" : "qrc:/assets/logo-light.svg"; sourceSize: Qt.size(36, 36) }
                Words { id: name; anchors { left: logo.right; leftMargin: 12; verticalCenter: parent.verticalCenter } text: L.name; weight: 650; font.pixelSize: 20; wrapMode: Text.NoWrap; visible: brand.x + x + implicitWidth + 16 < (update.visible ? update.x : modes.x) }
                Tap { radius: 18; label: T.t("about"); onPressedOn: about.open() }
            }
            Update { id: update; anchors { right: modes.left; rightMargin: 12; verticalCenter: parent.verticalCenter } }
            Segments {
                id: modes
                anchors { right: parent.right; rightMargin: frame.room; verticalCenter: parent.verticalCenter }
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
            tiles: [...simpleView.tiles, simpleView.printer, ...simpleView.wides]
            onAboutPrinters: simpleView.printers.open()
        }
        Bar {
            id: bar
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 24; bottomMargin: L.counts ? 38 : 24 }
            onGo: window.begin()
        }
        // Small, but always in sight.
        Item {
            visible: L.counts
            anchors { horizontalCenter: parent.horizontalCenter; top: bar.bottom; topMargin: 5 }
            width: said.implicitWidth + 24; height: 28
            Words { id: said; anchors.centerIn: parent; text: T.t(L.counting ? "count_on" : "count_off"); color: Look.soft; font.pixelSize: 13; font.underline: true; wrapMode: Text.NoWrap }
            Tap { radius: 14; label: said.text; onPressedOn: counting.open() }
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
    Frame { id: frame; anchors.fill: parent; window: window; ink: L.state === "home" ? Look.soft : Look.heroInk }
    Confirm { id: confirm }
    About { id: about }
    Counting { id: counting }

    onClosing: close => { if (["writing", "verifying", "downloading", "preparing"].includes(L.state)) { close.accepted = false; work.stop.open() } }
}
