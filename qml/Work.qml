import QtQuick

// While it works, and how it ended.
Rectangle {
    id: root
    color: Look.hero
    readonly property bool done: L.state === "done"
    readonly property bool failed: L.state === "failed"
    readonly property bool measured: L.part >= 0
    readonly property string key: L.facts.boot_key ?? ""
    Sky { anchors.fill: parent }

    // ------------------------------------------------ busy
    Column {
        anchors.centerIn: parent
        spacing: 28
        visible: !root.done && !root.failed
        Item {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 260; height: 260
            Ring { anchors.fill: parent; part: root.measured ? L.part : -1; line: 14; rest: Qt.alpha(Look.primary, 0.25) }
            Words { anchors.centerIn: parent; visible: root.measured; text: Math.floor(L.part * 100) + "%"; color: Look.heroInk; weight: 700; font.pixelSize: 64; font.features: ({ tnum: 1 }) }
            Rocket { anchors.centerIn: parent; visible: !root.measured; width: 130; body: Look.primary; window: Look.hero }
        }
        Column {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(560, root.width - 80); spacing: 8
            Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; color: Look.heroInk; weight: 650; font.pixelSize: 28; text: T.t("step_" + (["preparing", "downloading", "writing", "verifying"].includes(L.state) ? L.state : "preparing")) }
            Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; color: Look.heroInk; text: T.t(L.state === "preparing" ? "step_permission" : L.drive === "image" ? "step_wait" : "step_keep") }
            Words {  // keeps its place, so nothing moves when it is known
                width: parent.width; horizontalAlignment: Text.AlignHCenter; color: Look.heroInk; weight: 600; font.features: ({ tnum: 1 })
                opacity: L.speed > 0 && ["writing", "verifying"].includes(L.state) ? 1 : 0
                text: T.t("per_second", L.sizeText(L.speed, 0)) + " · " + (L.minutes < 1 ? T.t("minute_left") : T.t("minutes_left", L.minutes))
                Behavior on opacity { NumberAnimation { duration: Look.calm } }
            }
        }
        Action { anchors.horizontalCenter: parent.horizontalCenter; kind: "card"; text: T.t("cancel"); onClicked: L.cancel() }
    }

    Launch {
        anchors.fill: parent
        visible: root.done
        middle: (root.width - box.width - box.side) / 2
        size: Math.min(170, middle * 1.1)
    }

    property alias keys: keys
    BootKeys { id: keys }
    property alias restart: restart
    Restart { id: restart }

    // ------------------------------------------------ over
    Rectangle {
        id: box
        readonly property real side: Math.max(28, (root.width - 940) * 0.3)
        anchors.verticalCenter: parent.verticalCenter
        x: root.done ? root.width - width - side : (root.width - width) / 2  // room for the rocket
        width: root.done ? 560 : 600; height: over.height + 56
        transformOrigin: Item.Right
        radius: 36
        color: Look.surface
        visible: root.done || root.failed
        scale: Math.min(1, (root.height - 24) / height) * (visible ? 1 : 0.94)  // long languages in a low window
        Behavior on scale { NumberAnimation { duration: Look.calm; easing.type: Easing.OutBack } }
        Column {
            id: over
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 28 }
            spacing: 14
            Blob {
                visible: root.failed
                width: 72; waves: 9; color: Look.error
                Symbol { anchors.centerIn: parent; icon: "priority_high"; color: Look.errorInk; font.pixelSize: 38; font.weight: 600 }
            }
            Words { width: parent.width; weight: 700; font.pixelSize: 32; text: T.t(root.failed ? "failed" : L.result ? "done_iso" : "done") }
            Words { width: parent.width; color: Look.soft; font.pixelSize: 16; visible: root.failed || L.result; text: root.failed ? T.t("error_" + L.problem) : T.t(L.plain ? "done_iso_plain" : "done_iso_more", L.result) }
            Column {
                width: parent.width; spacing: 11
                visible: root.done && !L.result
                Repeater {
                    model: [T.t("next_1"), root.key ? T.t("next_2", root.key) : T.t("next_2_other"), T.t("next_3")]
                    Row {
                        id: step
                        required property var modelData
                        required property int index
                        width: parent.width; spacing: 14
                        Rectangle { width: 32; height: 32; radius: 16; color: Look.tint; Words { anchors.centerIn: parent; text: step.index + 1; weight: 700; color: Look.tintInk } }
                        Column {
                            width: parent.width - 46; spacing: 10; topPadding: 5
                            Words { width: parent.width; text: step.modelData; font.pixelSize: 16 }
                            // What to look for in the boot menu: it shows the name that the drive gives itself.
                            Rectangle {
                                width: parent.width; height: menu.height + 24; radius: 18; color: Look.card
                                visible: step.index === 1 && L.driveName
                                Action { anchors { right: parent.right; rightMargin: 8; bottom: parent.bottom; bottomMargin: 9 } kind: "plain"; icon: "keyboard"; text: T.t("keys_other"); onClicked: keys.open() }
                                Column {
                                    id: menu
                                    x: 16; y: 12; width: parent.width - 32; spacing: 8
                                    Words { width: parent.width; text: T.t("menu_name"); font.pixelSize: 13; color: Look.soft }
                                    Rectangle {
                                        width: Math.min(parent.width - 190, line.implicitWidth + 62); height: 38; radius: 12; color: Look.primary
                                        Symbol { id: plug; x: 12; anchors.verticalCenter: parent.verticalCenter; icon: "usb"; font.pixelSize: 20; color: Look.primaryInk }
                                        Words { id: line; x: 40; width: parent.width - 54; anchors.verticalCenter: parent.verticalCenter; text: "UEFI: " + L.driveName; weight: 600; wrapMode: Text.NoWrap; elide: Text.ElideRight; color: Look.primaryInk }
                                    }
                                }
                            }
                        }
                    }
                }
                // The code is only for who does not use the button, but without it the choices are gone.
                Rectangle {
                    width: parent.width; height: Math.max(codeText.height, 44) + 24; radius: 18; color: Look.tint
                    visible: L.code
                    Column {
                        id: codeText
                        anchors { left: parent.left; leftMargin: 16; right: digits.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
                        spacing: 2
                        Words { width: parent.width; text: T.t("code_title"); weight: 650; color: Look.tintInk }
                        Words { width: parent.width; text: T.t(L.canStart ? "code_button" : "code_always"); font.pixelSize: 13; color: Look.tintInk }
                    }
                    Rectangle {
                        id: digits
                        anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                        width: letters.implicitWidth + 28; height: 44; radius: 14; color: Look.surface
                        Words { id: letters; anchors.centerIn: parent; text: L.code.slice(0, 4) + "-" + L.code.slice(4); weight: 700; font.pixelSize: 21; font.letterSpacing: 1.5; wrapMode: Text.NoWrap }
                    }
                }
                Rectangle {
                    width: parent.width; height: Math.max(24, care.height) + 24; radius: 18; color: Look.pink
                    Symbol { id: sign; x: 14; anchors.verticalCenter: parent.verticalCenter; icon: "warning"; filled: true; font.pixelSize: 24; color: care.color }
                    Words { id: care; anchors { left: sign.right; leftMargin: 12; right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter } color: Look.dark ? "#ffd8e4" : "#31111d"; font.pixelSize: 14; text: T.t("backup") }
                }
            }
            Row {
                anchors.right: parent.right; spacing: 8; topPadding: 6
                readonly property bool start: root.done && !L.result && L.canStart
                Action { visible: root.done && !L.result && L.canRestart && !L.canStart; kind: "plain"; text: T.t("restart"); onClicked: L.restart() }
                Action { kind: parent.start ? "plain" : "main"; text: T.t(root.failed ? "back" : "ready"); onClicked: L.home() }
                Action { visible: parent.start; icon: "rocket_launch"; text: T.t("start_now"); onClicked: { L.starting = ""; restart.open() } }
            }
        }
    }
}
