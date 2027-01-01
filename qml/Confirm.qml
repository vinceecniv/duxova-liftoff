import QtQuick
import QtQuick.Controls.Basic as C

// The one question: a drive is emptied.
C.Popup {
    id: root
    property bool passwords: false  // its own page, so the question stays one question
    property bool same: true
    readonly property bool chosen: !!L.password || !!L.passphrase
    readonly property bool account: !L.off.includes("account")
    readonly property bool disk: L.answers.disk?.encrypt !== false
    readonly property var drive: L.drives.find(d => d.device === L.drive)
    anchors.centerIn: C.Overlay.overlay
    width: 480
    padding: 28
    modal: true
    focus: true
    C.Overlay.modal: Rectangle { color: "#99000000" }
    background: Rectangle { radius: 32; color: Look.raised }
    enter: Transition { NumberAnimation { property: "scale"; from: 0.94; to: 1; duration: Look.quick; easing.type: Easing.OutCubic } NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Look.quick } }
    onAboutToShow: { passwords = false; same = !account ? false : !L.passphrase || L.passphrase === L.password }
    function login(text) { L.password = text; if (same && disk) L.passphrase = text }
    onOpened: no.forceActiveFocus()
    // The stick left: then there is nothing to confirm.
    onDriveChanged: if (!drive) close()
    component Weak: Row {
        property bool shown
        visible: shown
        width: parent.width; spacing: 10; topPadding: 4
        Symbol { y: parent.topPadding; icon: "warning"; filled: true; color: Look.error; font.pixelSize: 20 }
        Words { width: parent.width - 30; text: T.t("password_weak"); font.pixelSize: 13; color: Look.error }
    }
    contentItem: Column {
        spacing: 16
        Symbol { icon: root.passwords ? "key" : "usb"; filled: true; color: Look.primary; font.pixelSize: 36 }
        Words { width: parent.width; text: root.passwords ? T.t("passwords_title") : T.t("erase", root.drive?.name ?? ""); weight: 650; font.pixelSize: 24 }
        Words { visible: !root.passwords; width: parent.width; color: Look.soft; text: root.drive ? T.t("erase_more", [L.sizeText(root.drive.size), ...root.drive.labels].join(", ")) : "" }
        Row {
            width: parent.width; spacing: 12
            visible: !L.plain && !root.passwords
            Symbol { icon: "lock"; font.pixelSize: 20 }
            Words { width: parent.width - 32; font.pixelSize: 14; color: Look.soft; text: T.t("sealed") }
        }
        // Not needed: what stays empty is a question of the installation.
        Action { visible: !root.passwords && !L.plain && (root.account || root.disk); kind: "tint"; icon: root.chosen ? "check" : "key"; text: T.t(root.chosen ? "passwords_chosen" : "passwords"); onClicked: { root.passwords = true; (root.account ? first : second).focusNow() } }
        Column {
            width: parent.width; spacing: 6
            visible: root.passwords && root.account
            Words { text: T.t("password_login"); weight: 600; font.pixelSize: 14 }
            Entry { id: first; width: parent.width; label: T.t("password_login"); hint: T.t("password_more"); secret: true; shown: true; text: L.password; onEdited: t => root.login(t); onAccepted: root.passwords = false }
            Weak { shown: Look.weak(first.text) }
        }
        Item {
            width: parent.width; height: Math.max(toggle.height, why.height)
            visible: root.passwords && root.account && root.disk
            Column {
                id: why
                anchors { left: parent.left; right: toggle.left; rightMargin: 16; verticalCenter: parent.verticalCenter }
                spacing: 2
                Words { width: parent.width; text: T.t("passwords_same"); weight: 600; font.pixelSize: 14 }
                Words { width: parent.width; text: T.t("passwords_same_more"); font.pixelSize: 13; color: Look.soft }
            }
            Toggle { id: toggle; anchors { right: parent.right; verticalCenter: parent.verticalCenter } on: root.same; label: T.t("passwords_same"); onToggled: on => { root.same = on; L.passphrase = on ? L.password : ""; if (!on) second.focusNow() } }
        }
        Column {
            width: parent.width; spacing: 6
            visible: root.passwords && root.disk && !root.same
            Words { text: T.t("passphrase"); weight: 600; font.pixelSize: 14 }
            Entry { id: second; width: parent.width; label: T.t("passphrase"); hint: T.t("password_more"); secret: true; shown: true; text: L.passphrase; onEdited: t => L.passphrase = t; onAccepted: root.passwords = false }
            Weak { shown: Look.weak(second.text) }
        }
        Words { visible: root.passwords && root.disk; width: parent.width; font.pixelSize: 13; color: Look.soft; text: T.t("passphrase_lost") }
        Row {
            anchors.right: parent.right; topPadding: 8
            visible: root.passwords
            Action { text: T.t("ready"); onClicked: root.passwords = false }
        }
        Row {
            anchors.right: parent.right; spacing: 8; topPadding: 8
            visible: !root.passwords
            Action { id: no; kind: "plain"; text: T.t("cancel"); onClicked: root.close() }
            Action { text: T.t("erase_make"); onClicked: { root.close(); L.start() } }
        }
    }
}
