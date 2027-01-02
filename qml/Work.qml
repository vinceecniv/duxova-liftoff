import QtQuick

// While it works, and how it ended.
Rectangle {
    id: root
    color: Look.hero
    // What is shown. A step that is ready stays for a moment, or nobody would ever see 100.
    property string now: L.state
    property real part: L.part
    readonly property bool done: now === "done"
    readonly property bool failed: now === "failed"
    readonly property bool measured: part >= 0
    property real since: 0  // when 100 appeared
    onPartChanged: since = part >= 1 ? Date.now() : 0
    function follow() { now = L.state; part = L.part }
    Connections {
        target: L
        function onStateChanged() {
            const further = ["writing", "verifying", "done"].includes(L.state)
            if (full.running && further) return
            if (further && L.state !== root.now && root.part > 0.9 && ["downloading", "writing", "verifying"].includes(root.now)) {
                root.part = 1
                full.interval = Math.max(1, 800 - (Date.now() - root.since))  // the last work on the drive counts too
                full.start()
                return
            }
            full.stop(); root.follow()
        }
    }
    Timer { id: full; onTriggered: root.follow() }
    readonly property string key: L.facts.boot_key ?? ""
    Sky { anchors.fill: parent }

    // In the place where it was before the work began.
    Row {
        x: 24; height: 76; spacing: 12
        opacity: root.done ? 0 : 1  // then the clouds carry the name
        Behavior on opacity { NumberAnimation { duration: Look.calm } }
        Image { anchors.verticalCenter: parent.verticalCenter; source: Look.dark ? "qrc:/assets/logo-dark.svg" : "qrc:/assets/logo-light.svg"; sourceSize: Qt.size(36, 36) }
        Words { anchors.verticalCenter: parent.verticalCenter; text: L.name; color: Look.heroInk; weight: 650; font.pixelSize: 20 }
    }

    // ------------------------------------------------ busy
    Ahead {
        id: ahead
        anchors { right: parent.right; rightMargin: box.side; verticalCenter: parent.verticalCenter }
        visible: !root.done && !root.failed
    }
    Column {
        id: busy
        readonly property real room: root.width - ahead.width - box.side
        x: (room - width) / 2
        anchors.verticalCenter: parent.verticalCenter
        spacing: 28
        visible: !root.done && !root.failed
        Item {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 400; height: 260
            // A ring for what comes first, and then the drive itself.
            readonly property bool flows: root.now === "writing" || root.now === "verifying"
            id: stage
            Ring { anchors.centerIn: parent; width: 260; opacity: stage.flows ? 0 : 1; visible: opacity > 0; part: root.measured ? root.part : -1; line: 14; rest: Qt.alpha(Look.primary, 0.25); Behavior on opacity { NumberAnimation { duration: Look.calm } } }
            Stream { y: 14; opacity: stage.flows ? 1 : 0; visible: opacity > 0; checking: root.now === "verifying"; file: L.drive === "image"; part: root.part; Behavior on opacity { NumberAnimation { duration: Look.calm } } }
            Row {
                anchors.horizontalCenter: parent.horizontalCenter
                y: stage.flows ? parent.height - height + 6 : (parent.height - height) / 2
                visible: root.measured
                spacing: 5
                Words {
                    id: number
                    text: Math.floor(root.part * 100); color: Look.heroInk; weight: 700; font.pixelSize: 76; font.letterSpacing: -2; font.features: ({ tnum: 1 })
                    Accessible.name: text + "%"
                }
                // In the middle of the height of the digits.
                Words { anchors { baseline: number.baseline; baselineOffset: -13 } text: "%"; color: Qt.alpha(Look.heroInk, 0.5); weight: 600; font.pixelSize: 40; Accessible.ignored: true }
            }
            Rocket { anchors.centerIn: parent; visible: !root.measured && !stage.flows; width: 130; body: Look.primary; window: Look.hero }
        }
        Column {
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(560, busy.room - 64); spacing: 8
            Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; color: Look.heroInk; weight: 650; font.pixelSize: 28; text: T.t("step_" + (["preparing", "downloading", "writing", "verifying"].includes(root.now) ? root.now : "preparing")) }
            Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; color: Look.heroInk; text: T.t(root.now === "preparing" ? (Qt.platform.os === "windows" ? "step_permission_windows" : "step_permission") : L.drive === "image" ? "step_wait" : "step_keep") }
            Words {  // keeps its place, so nothing moves when it is known
                width: parent.width; horizontalAlignment: Text.AlignHCenter; color: Look.heroInk; weight: 600; font.features: ({ tnum: 1 })
                readonly property bool fetches: root.now === "downloading"
                readonly property real speed: fetches ? L.fetchSpeed : L.speed
                opacity: speed > 0 && ["downloading", "writing", "verifying"].includes(root.now) ? 1 : 0
                text: T.t("per_second", L.sizeText(speed, speed < 10e6 ? 1 : 0)) + " · " + Look.left(fetches ? L.fetchMinutes : L.minutes)
                Behavior on opacity { NumberAnimation { duration: Look.calm } }
            }
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 10
            Action { kind: root.now === "verifying" ? "plain" : "card"; text: T.t("cancel"); enabled: L.state !== "done"; onClicked: stop.open() }
            Action { visible: root.now === "verifying"; kind: "card"; icon: "skip_next"; text: T.t("skip_check"); enabled: !skipped; property bool skipped: false; onVisibleChanged: skipped = false; onClicked: { skipped = true; L.skipCheck() } }
        }
    }

    Launch {
        anchors.fill: parent
        visible: root.done
        middle: (root.width - box.width - box.side) / 2
        size: Math.min(170, middle * 1.1)
        low: box.y + box.height
    }

    property alias ahead: ahead
    property alias stop: stop
    Stop { id: stop }
    property alias keys: keys
    BootKeys { id: keys }
    property alias restart: restart
    Restart { id: restart }

    // ------------------------------------------------ over
    Rectangle {
        id: box
        readonly property real side: Math.max(28, (root.width - 940) * 0.3)
        readonly property real air: Math.min(1, Math.max(0, (root.height - 660) / 200))  // more room between things where the window has it
        readonly property real edge: 28 + 12 * air
        readonly property real free: 64  // above it, for the buttons of the window
        anchors { verticalCenter: parent.verticalCenter; verticalCenterOffset: Math.max(0, free - (root.height - height * fit) / 2) }
        readonly property real fit: Math.min(1, (root.height - 12 - free) / height)  // long languages in a low window
        x: root.done ? root.width - width - side : (root.width - width) / 2  // room for the rocket
        width: root.done ? Math.min(560 + 50 * air, Math.max(560, root.width * 0.55)) : 600; height: over.height + 2 * edge
        transformOrigin: Item.Right
        radius: 36
        color: Look.surface
        visible: root.done || root.failed
        scale: fit * (visible ? 1 : 0.94)
        Behavior on scale { NumberAnimation { duration: Look.calm; easing.type: Easing.OutBack } }
        Column {
            id: over
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: box.edge }
            spacing: 14 + 12 * box.air
            Blob {
                visible: root.failed
                width: 72; waves: 9; color: Look.error
                Symbol { anchors.centerIn: parent; icon: "priority_high"; color: Look.errorInk; font.pixelSize: 38; font.weight: 600 }
            }
            Words { width: parent.width; weight: 700; font.pixelSize: 32; text: T.t(root.failed ? "failed" : L.result ? "done_iso" : "done") }
            Words { width: parent.width; color: Look.soft; font.pixelSize: 16; visible: root.failed; text: T.t("error_" + L.problem) }
            // The ISO, as a file manager shows it, and what to do with it.
            Column {
                width: parent.width; spacing: 11 + 11 * box.air
                visible: root.done && L.result
                Rectangle {
                    width: parent.width; height: facts.height + 32 + 12 * box.air; radius: 18; color: Look.card
                    Rectangle {
                        id: paper
                        x: 16; anchors.verticalCenter: parent.verticalCenter
                        width: 60; height: 60; radius: 18; color: Look.primary
                        Symbol { anchors.centerIn: parent; icon: "album"; filled: true; color: Look.primaryInk; font.pixelSize: 34 }
                    }
                    Column {
                        id: facts
                        readonly property int cut: Math.max(L.result.lastIndexOf("/"), L.result.lastIndexOf("\\"))
                        anchors { left: paper.right; leftMargin: 16; right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter }
                        spacing: 3
                        Words { width: parent.width; text: L.result.slice(facts.cut + 1); weight: 650; font.pixelSize: 17; wrapMode: Text.NoWrap; elide: Text.ElideMiddle }
                        Words { width: parent.width; text: L.result.slice(0, Math.max(1, facts.cut)); color: Look.soft; font.pixelSize: 14; wrapMode: Text.NoWrap; elide: Text.ElideMiddle }
                        Words { width: parent.width; text: "ISO · " + L.sizeText(L.resultSize, 1); color: Look.soft; font.pixelSize: 14 }
                    }
                }
                Repeater {
                    model: [T.t("iso_1"), T.t("iso_2"), T.t(L.plain ? "iso_3_plain" : "iso_3")]
                    Row {
                        id: turn
                        required property var modelData
                        required property int index
                        width: parent.width; spacing: 14
                        Rectangle { width: 32; height: 32; radius: 16; color: Look.tint; Words { anchors.centerIn: parent; text: turn.index + 1; weight: 700; color: Look.tintInk } }
                        Words { width: parent.width - 46; topPadding: 5; text: turn.modelData; font.pixelSize: 16 }
                    }
                }
                Rectangle {
                    visible: !L.plain
                    width: parent.width; height: Math.max(24, mine.height) + 24 + 12 * box.air; radius: 18; color: Look.pink
                    Symbol { id: shut; x: 14; anchors.verticalCenter: parent.verticalCenter; icon: "lock"; filled: true; font.pixelSize: 24; color: mine.color }
                    Words { id: mine; anchors { left: shut.right; leftMargin: 12; right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter } color: Look.dark ? "#ffd8e4" : "#31111d"; font.pixelSize: 14; text: T.t("iso_private") }
                }
            }
            Column {
                width: parent.width; spacing: 11 + 11 * box.air
                visible: root.done && !L.result
                Repeater {
                    model: [T.t("next_1"), root.key ? T.t("next_2", "<b>" + root.key + "</b>") : T.t("next_2_other"), T.t("next_3")]
                    Row {
                        id: step
                        required property var modelData
                        required property int index
                        width: parent.width; spacing: 14
                        Rectangle { width: 32; height: 32; radius: 16; color: Look.tint; Words { anchors.centerIn: parent; text: step.index + 1; weight: 700; color: Look.tintInk } }
                        Column {
                            width: parent.width - 46; spacing: 10 + 4 * box.air; topPadding: 5
                            Words { width: parent.width; text: step.modelData; textFormat: Text.StyledText; font.pixelSize: 16 }
                            // The key to press, and what to look for in the menu that it opens: the name that the drive gives itself.
                            Rectangle {
                                width: parent.width; height: Math.max(press.height, menu.height) + 24 + 12 * box.air; radius: 18; color: Look.card
                                visible: step.index === 1; clip: true  // the finger comes from below
                                KeyPress { id: press; x: 16; anchors.verticalCenter: parent.verticalCenter; running: root.done; keys: root.key ? [root.key] : ["F12", "F11", "F9", "Esc"] }
                                Column {
                                    id: menu
                                    anchors { left: press.right; leftMargin: 14; right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
                                    spacing: 6 + 3 * box.air
                                    Words { visible: L.driveName; width: parent.width; text: T.t("menu_name"); font.pixelSize: 13; color: Look.soft }
                                    Rectangle {
                                        visible: L.driveName
                                        width: Math.min(parent.width, line.implicitWidth + 62); height: 38; radius: 12; color: Look.primary
                                        Symbol { id: plug; x: 12; anchors.verticalCenter: parent.verticalCenter; icon: "usb"; font.pixelSize: 20; color: Look.primaryInk }
                                        Words { id: line; x: 40; width: parent.width - 54; anchors.verticalCenter: parent.verticalCenter; text: "UEFI: " + L.driveName; weight: 600; wrapMode: Text.NoWrap; elide: Text.ElideRight; color: Look.primaryInk }
                                    }
                                    // For who takes the drive to another computer.
                                    Item {
                                        width: other.implicitWidth; height: 26
                                        Words { id: other; anchors.verticalCenter: parent.verticalCenter; text: T.t("keys_other"); weight: 600; font.pixelSize: 14; font.underline: true; color: Look.primary; wrapMode: Text.NoWrap }
                                        Tap { radius: 8; label: other.text; onPressedOn: root.keys.open() }
                                    }
                                }
                            }
                        }
                    }
                }
                // The code is only for who does not use the button, but without it the choices are gone.
                Rectangle {
                    width: parent.width; height: Math.max(codeText.height, 44) + 24 + 12 * box.air; radius: 18; color: Look.tint
                    visible: L.code
                    Symbol { id: lock; x: 14; anchors.verticalCenter: parent.verticalCenter; icon: "key"; filled: true; font.pixelSize: 24; color: Look.tintInk }
                    Column {
                        id: codeText
                        anchors { left: lock.right; leftMargin: 12; right: digits.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
                        spacing: 2 + 3 * box.air
                        Words { width: parent.width; text: T.t("code_title"); weight: 650; color: Look.tintInk }
                        Words { width: parent.width; text: T.t(L.canStart ? "code_button" : "code_always"); font.pixelSize: 13; color: Look.tintInk }
                    }
                    Rectangle {
                        id: digits
                        anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                        width: letters.implicitWidth + 28; height: 44; radius: 14; color: Look.surface
                        Words { id: letters; anchors.centerIn: parent; text: (L.code.match(/.{4}/g) ?? []).join("-"); font.family: "Liftoff Code"; weight: 700; font.pixelSize: L.code.length > 8 ? 18 : 23; font.letterSpacing: 1; wrapMode: Text.NoWrap }
                    }
                }
                // This screen is gone once the computer restarts.
                Item {
                    width: parent.width; height: Math.max(24, photo.height)
                    Symbol { id: camera; x: 14; anchors.verticalCenter: parent.verticalCenter; icon: "photo_camera"; filled: true; font.pixelSize: 24; color: Look.primary }
                    Words { id: photo; anchors { left: camera.right; leftMargin: 12; right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter } font.pixelSize: 14; textFormat: Text.StyledText; text: T.t(L.code ? "photo_code" : "photo_key") }
                }
                Rectangle {
                    width: parent.width; height: Math.max(24, care.height) + 24 + 12 * box.air; radius: 18; color: Look.pink
                    Symbol { id: sign; x: 14; anchors.verticalCenter: parent.verticalCenter; icon: "warning"; filled: true; font.pixelSize: 24; color: care.color }
                    Words { id: care; anchors { left: sign.right; leftMargin: 12; right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter } color: Look.dark ? "#ffd8e4" : "#31111d"; font.pixelSize: 14; text: T.t("backup") }
                }
            }
            Row {
                anchors.right: parent.right; spacing: 8; topPadding: 6
                readonly property bool start: root.done && !L.result && L.canStart
                Action { visible: root.done && !L.result && L.canRestart && !L.canStart; kind: "plain"; text: T.t("restart"); onClicked: L.restart() }
                Action { visible: root.done && L.result; kind: "tint"; icon: "folder_open"; text: T.t("open_folder"); onClicked: L.showFile(L.result) }
                Action { kind: parent.start ? "plain" : "main"; text: T.t(root.failed ? "back" : "ready"); onClicked: root.failed ? L.home() : L.finish() }
                Action { visible: parent.start; icon: "liftoff"; text: T.t("start_now"); onClicked: { L.starting = ""; restart.open() } }
            }
        }
    }
}
