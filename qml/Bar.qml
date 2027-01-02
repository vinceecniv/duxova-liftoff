import QtQuick
import QtQuick.Controls.Basic as C
import QtQuick.Dialogs

// Where it goes, and the button.
Rectangle {
    id: root
    signal go()
    height: 92
    radius: 32
    color: Look.card

    readonly property var chosen: L.drives.find(d => d.device === L.drive)
    readonly property var image: L.images.find(i => i.path === L.image)
    readonly property bool downloads: L.image === "stable" || L.image === "testing"

    FileDialog { id: pick; nameFilters: ["ISO (*.iso)"]; onAccepted: L.addImage(selectedFile) }

    Rectangle {
        id: where
        readonly property bool more: L.drive !== "image" && L.drives.length > 1
        anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter }
        width: Math.min(400, root.width * 0.4); height: 64
        radius: 22
        color: Look.raised
        Column {
            anchors { left: kind.right; leftMargin: 14; right: parent.right; rightMargin: where.more ? 42 : 12; verticalCenter: parent.verticalCenter }
            Words { width: parent.width; weight: 600; elide: Text.ElideRight; wrapMode: Text.NoWrap; text: L.drive === "image" ? T.t("virtual") : root.chosen ? root.chosen.name : L.drives.length ? T.t("choose_stick") : T.t(L.released ? "released" : "insert_stick") }
            Words { width: parent.width; font.pixelSize: 13; color: Look.soft; elide: Text.ElideRight; wrapMode: Text.NoWrap; text: L.drive === "image" ? T.t(L.plain ? "virtual_plain" : "virtual_more") : root.chosen ? [L.sizeText(root.chosen.size), ...root.chosen.labels].join(" · ") : L.drives.length ? "" : T.t(L.released ? "released_more" : "insert_more"); visible: text }
        }
        Symbol { id: arrow; anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter } visible: where.more; icon: "expand_less" }
        Tap { enabled: where.more; label: T.t("choose_stick"); onPressedOn: menu.open() }
        // A drive, or a file for a virtual machine. These words are the same in all languages.
        Segments {
            id: kind
            anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter }
            color: Look.high; room: 26
            options: [{ value: "usb", text: "USB" }, { value: "image", text: "ISO" }]
            value: L.drive === "image" ? "image" : "usb"
            onChosen: v => { if (v !== value) L.choose(v === "image" ? v : L.drives.length === 1 ? L.drives[0].device : "") }
        }

        C.Popup {
            id: menu
            y: -height - 8; width: where.width; padding: 8
            background: Rectangle { radius: 22; color: Look.raised; border.color: Look.line }
            contentItem: Column {
                Repeater {
                    model: L.drives.map(d => ({ value: d.device, icon: "usb", text: d.name, more: [L.sizeText(d.size), ...d.labels].join(" · ") }))
                    Rectangle {
                        id: line
                        required property var modelData
                        width: parent.width; height: 60; radius: 16
                        color: modelData.value === L.drive ? Look.tint : "transparent"
                        Symbol { id: mark; x: 14; anchors.verticalCenter: parent.verticalCenter; icon: line.modelData.icon; filled: true }
                        Column {
                            anchors { left: mark.right; leftMargin: 14; right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                            Words { width: parent.width; text: line.modelData.text; weight: 600; elide: Text.ElideRight; wrapMode: Text.NoWrap }
                            Words { width: parent.width; text: line.modelData.more; font.pixelSize: 13; color: Look.soft; elide: Text.ElideRight; wrapMode: Text.NoWrap }
                        }
                        Tap { label: line.modelData.text; onPressedOn: { L.choose(line.modelData.value); menu.close() } }
                    }
                }
            }
        }
    }

    Item {
        id: source
        readonly property var release: L.releases[L.image] ?? null
        readonly property var newer: root.image && L.releases.stable && L.releases.stable.date > root.image.date ? L.releases.stable : null
        readonly property bool wrong: L.state === "home" && L.problem
        readonly property bool busy: L.fetched >= 0
        anchors { left: where.right; leftMargin: 8; right: make.left; rightMargin: 16; verticalCenter: parent.verticalCenter }
        height: 64
        Tap { radius: 16; label: T.t("choose_iso"); onPressedOn: pick.open() }
        Column {
            anchors { left: parent.left; leftMargin: 14; right: side.visible ? side.left : open.visible ? open.left : parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
            Words { width: parent.width; elide: Text.ElideRight; wrapMode: Text.NoWrap; weight: 500; text: root.downloads ? "Duxova " + (source.release?.version ?? "") : root.image ? "Duxova " + root.image.version : T.t("choose_iso") }
            Words {
                width: parent.width; elide: Text.ElideRight; wrapMode: Text.NoWrap; font.pixelSize: 13
                color: source.wrong ? Look.error : Look.soft
                text: source.wrong ? T.t("error_" + L.problem) : source.busy ? (L.fetchSpeed > 0 ? (whole.implicitWidth <= width ? whole.text : whole.short_) : T.t("fetching", Math.floor(L.fetched * 100) + "%")) : root.downloads ? T.t(L.metered ? "metered" : "will_download", L.sizeText(source.release?.size ?? 0))
                    : source.newer ? T.t("newer") : root.image ? T.t("is_here") : T.t("choose_iso_more")
            }
        }
        // The speed only where it fits: half a number says nothing.
        Words {
            id: whole
            readonly property string short_: Math.floor(L.fetched * 100) + "% · " + Look.left(L.fetchMinutes)
            visible: false; wrapMode: Text.NoWrap; font.pixelSize: 13
            text: short_ + " · " + T.t("per_second", L.sizeText(L.fetchSpeed, L.fetchSpeed < 10e6 ? 1 : 0))
        }
        // The right one is chosen already; this is for who wants another.
        Rectangle {
            id: open
            anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
            width: 40; height: 40; radius: 20; color: Look.raised
            visible: !source.busy && (!side.wanted || source.width > 300)
            Symbol { anchors.centerIn: parent; icon: "folder_open"; font.pixelSize: 22 }
            Tap { label: T.t("choose_iso"); onPressedOn: pick.open() }
        }
        Rectangle {
            id: side
            readonly property bool wanted: source.busy || root.downloads || !!source.newer
            anchors { right: open.visible ? open.left : parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter }
            width: 40; height: 40; radius: 20; color: source.busy ? "transparent" : Look.raised
            visible: wanted
            Ring { anchors.centerIn: parent; width: 48; visible: source.busy; part: L.fetched; line: 3.5; waves: 9; swing: 1.6 }
            Symbol { anchors.centerIn: parent; icon: source.busy ? "close" : "download"; font.pixelSize: 22 }
            Tap { label: T.t(source.busy ? "stop_download" : "download"); onPressedOn: source.busy ? L.stopFetch() : L.fetch(root.downloads ? L.image : "stable") }
        }
    }
    Action {
        id: make
        anchors { right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter }
        large: true
        icon: "liftoff"
        text: L.drive === "image" ? T.t("make_iso") : T.t("make")
        // First everything that comes along is known. A large network may have many printers: nobody waits long for those,
        // and who starts before they are found still gets them.
        property bool patient: true
        Timer { interval: 12000; running: true; onTriggered: make.patient = false }
        enabled: L.drive && L.image && !L.looking && (L.plain || !L.searching || !patient)
        onClicked: root.go()
    }
}
