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
        }
        Action { anchors.horizontalCenter: parent.horizontalCenter; kind: "card"; text: T.t("cancel"); onClicked: L.cancel() }
    }

    // ------------------------------------------------ over
    Rectangle {
        anchors.centerIn: parent
        width: 600; height: over.height + 72
        radius: 36
        color: Look.surface
        visible: root.done || root.failed
        scale: visible ? 1 : 0.94
        Behavior on scale { NumberAnimation { duration: Look.calm; easing.type: Easing.OutBack } }
        Column {
            id: over
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 36 }
            spacing: 18
            Blob {
                width: 72; waves: 9; color: root.failed ? Look.error : Look.primary
                Symbol { anchors.centerIn: parent; icon: root.failed ? "priority_high" : "check"; color: root.failed ? Look.errorInk : Look.primaryInk; font.pixelSize: 38; font.weight: 600 }
            }
            Words { width: parent.width; weight: 700; font.pixelSize: 32; text: T.t(root.failed ? "failed" : L.result ? "done_iso" : "done") }
            Words { width: parent.width; color: Look.soft; font.pixelSize: 16; visible: root.failed || L.result; text: root.failed ? T.t("error_" + L.problem) : T.t(L.plain ? "done_iso_plain" : "done_iso_more", L.result) }
            Column {
                width: parent.width; spacing: 14
                visible: root.done && !L.result
                Repeater {
                    model: [T.t("next_1"), root.key ? T.t("next_2", root.key) : T.t("next_2_other"), T.t("next_3")]
                    Row {
                        id: step
                        required property var modelData
                        required property int index
                        width: parent.width; spacing: 14
                        Rectangle { width: 32; height: 32; radius: 16; color: Look.tint; Words { anchors.centerIn: parent; text: step.index + 1; weight: 700; color: Look.tintInk } }
                        Words { width: parent.width - 46; text: step.modelData; font.pixelSize: 16; anchors.verticalCenter: parent.verticalCenter }
                    }
                }
                Words { width: parent.width; topPadding: 4; color: Look.soft; font.pixelSize: 14; text: T.t("backup") }
            }
            Row {
                anchors.right: parent.right; spacing: 8; topPadding: 6
                Action { visible: root.done && !L.result && L.canRestart; kind: "plain"; text: T.t("restart"); onClicked: L.restart() }
                Action { text: T.t(root.failed ? "back" : "ready"); onClicked: L.home() }
            }
        }
    }
}
