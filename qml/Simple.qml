import QtQuick

// One look, one button.
Item {
    id: root

    // "HP" and "HP EliteDesk", "ASUSTeK COMPUTER INC." and "ASUS TUF": many models start with the make already.
    function maker(make, model) {
        return model && make.toLowerCase().startsWith(model.split(" ")[0].toLowerCase()) ? model : [make, model].filter(t => t).join(" ")
    }

    readonly property var a: L.answers
    readonly property var system: a.system ?? {}
    readonly property var taken: (a.wifi ?? []).filter(n => n.take)
    readonly property var power: a.settings?.power?.plugged_in ?? a.settings?.power?.battery
    readonly property bool fits: L.facts.x86_64 !== false && L.facts.uefi !== false && !(L.facts.memory < 3.5e9)

    readonly property var tiles: [
        { key: "language", icon: "language", text: T.t("language"), value: system.language ? L.localeName(system.language) : "" },
        { key: "keyboard", icon: "keyboard", text: T.t("keyboard"), value: system.keyboard ? T.keyboard(system.keyboard.layout, system.keyboard.variant ?? "") : "" },
        { key: "account", icon: "person", text: T.t("account"), value: a.user?.full_name ?? "" },
        { key: "wifi", icon: "wifi", text: T.t("wifi"), value: taken.map(n => n.name).join(", ") },
        { key: "wallpaper", icon: "wallpaper", text: T.t("wallpaper"), value: L.files.wallpaper ? T.t("as_now") : "", image: L.files.wallpaper },
        { key: "picture", icon: "account_circle", text: T.t("picture"), value: L.files.picture ? T.t("as_now") : "", image: L.files.picture },
        { key: "screens", icon: "desktop_windows", text: T.t("screens"), value: !a.screens?.length ? "" : a.screens.length > 1 ? T.t("screens_same", a.screens.length) : Math.round(a.screens[0].scale * 100) + "%" },
        { key: "power", icon: "bedtime", text: T.t("power"), value: power?.screen_off > 0 ? T.t("screen_after", Math.round(power.screen_off)) : power ? T.t("screen_never") : "" },
        { key: "theme", icon: ({ dark: "dark_mode", auto: "routine" })[a.settings?.theme] ?? "light_mode", text: T.t("theme"), value: a.settings?.theme ? T.t(a.settings.theme) : "" }
    ].filter(t => t.value)
    // Below the others, over the whole width: most computers have none, and the names need room.
    readonly property var wides: [
        { key: "dux_shell", icon: "tune", text: "Dux Shell", value: a.dux_shell ? T.t("shell_short") : "" },
        { key: "extras", icon: "extension", text: T.t("extras"), value: (a.extras ?? []).map(e => T.t("name_" + e)).join(", ") }
    ].filter(t => t.value)
    // In the last row of the others where that has a place left, or else below them.
    readonly property var printer: {
        const all = a.printers ?? [], along = all.filter(p => p.take && !Look.byHand(p)), self = all.filter(Look.byHand), names = list => list.map(p => p.name).join(", ")
        return { key: "printers", icon: "print", text: T.t("printers"), more: all.length ? T.t("printers") : "", stuck: all.length > 0 && self.length === all.length,
            value: along.length ? names(along) : self.length ? T.t("printers_by_hand", names(self)) : L.searching ? T.t("searching") : "", busy: L.searching }
    }
    readonly property string notice: Look.shellNotice(a)
    signal otherLanguage()

    // The cards come in one after the other, once. Not when they are made: they also change while somebody looks.
    property real arrival: 0
    readonly property bool ready: !L.looking  // in between, or every change in L starts the animation again
    readonly property var nothing: ({ key: "", icon: "", text: "", value: "" })
    NumberAnimation on arrival { from: 0; to: 24; duration: 24 * 55; running: root.ready }
    function arrived(index) { const t = Math.max(0, Math.min(1, (arrival - index) / 6)); return 1 - Math.pow(1 - t, 3) }

    property alias how: how
    property alias printers: printers
    How { id: how }
    Printers { id: printers }
    Rectangle {
        id: hero
        readonly property bool low: root.height < 540
        width: Math.min(400, root.width * 0.37); height: root.height
        radius: 32
        color: Look.hero
        // Rounded corners for what drifts in it.
        Sky { id: sky; anchors.fill: parent }
        Corners { anchors.fill: parent; radius: 32 }
        Column {
            id: words
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: hero.low ? 26 : 32; topMargin: hero.low ? 24 : 40 }
            spacing: hero.low ? 10 : 14
            Words { width: parent.width; text: T.t(L.plain ? (L.drive === "image" ? "plain_title_iso" : "plain_title") : "hero"); color: Look.heroInk; weight: 700; font.pixelSize: hero.low ? 30 : 36; lineHeight: 1.02 }
            Words { width: parent.width; text: T.t(L.plain ? (L.drive === "image" ? "plain_more_iso" : "plain_more") : L.facts.duxova ? "hero_again" : "hero_more"); color: Look.heroInk; font.pixelSize: hero.low ? 14 : 16; lineHeight: 1.15 }
            // The steps, where the window has the room.
            Column {
                width: parent.width; spacing: 10; topPadding: 6; bottomPadding: 4
                visible: !L.plain && root.height > 720
                Repeater {
                    model: ["how_1", "how_2", "how_3"]
                    Row {
                        id: step
                        required property string modelData
                        required property int index
                        width: parent.width; spacing: 12
                        Rectangle { width: 28; height: 28; radius: 14; color: Qt.alpha(Look.heroInk, 0.14); Words { anchors.centerIn: parent; text: step.index + 1; weight: 700; font.pixelSize: 14; color: Look.heroInk } }
                        Words { width: parent.width - 40; topPadding: 4; text: T.t(step.modelData); weight: 600; color: Look.heroInk }
                    }
                }
            }
            Action { kind: "card"; icon: "help"; text: T.t("how"); onClicked: how.open() }
        }
        Rocket {
            id: rocket
            readonly property real room: parent.height - words.y - words.height - 20 - box.height - 20
            width: Math.min(168, room * 0.84)
            visible: room > 110
            anchors.horizontalCenter: parent.horizontalCenter
            y: words.y + words.height + (room + 20 - height) / 2 + Math.sin(sky.time * 2 * Math.PI * 30) * 5
            body: Look.primary; window: Look.hero
        }
        Rectangle {
            id: box
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 20 }
            height: facts.height + 32
            radius: 22
            color: Look.dark ? "#cc1d1b20" : "#d9ffffff"
            opacity: L.looking ? 0 : 1
            Behavior on opacity { NumberAnimation { duration: Look.calm } }
            Column {
                id: facts
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16; leftMargin: 20 }
                spacing: 8
                Words { width: parent.width; text: root.maker(L.facts.vendor ?? "", L.facts.product ?? "") || T.t("this_computer"); weight: 600; elide: Text.ElideRight; wrapMode: Text.NoWrap }
                Row {
                    spacing: 8; width: parent.width
                    Symbol { y: Math.round((verdict.height / Math.max(1, verdict.lineCount) - height) / 2); icon: root.fits ? "check_circle" : "warning"; filled: true; font.pixelSize: 20; color: root.fits ? Look.primary : Look.error }
                    Words {
                        id: verdict  // the symbol is in the middle of its first line
                        width: parent.width - 28; font.pixelSize: 14; color: Look.soft
                        text: L.facts.x86_64 === false ? T.t("no_cpu") : L.facts.uefi === false ? T.t("no_uefi") : L.facts.memory < 3.5e9 ? T.t("no_memory") : T.t("fits")
                    }
                }
            }
        }
    }

    Item {
        anchors { left: hero.right; leftMargin: 28; right: parent.right; top: parent.top; bottom: parent.bottom }
        // A short list, in the middle of the height.
        Column {
            anchors { left: parent.left; right: parent.right; leftMargin: 20; rightMargin: 20; verticalCenter: parent.verticalCenter }
            spacing: hero.low ? 14 : 28
            visible: L.plain
            Repeater {
                model: [{ icon: "shield", text: "plain_1" }, { icon: "checklist", text: "plain_2" }, { icon: "group", text: "plain_3" }]
                Row {
                    id: point
                    required property var modelData
                    width: parent.width; spacing: 20
                    Rectangle { width: 52; height: 52; radius: 17; color: Look.tint; Symbol { anchors.centerIn: parent; icon: point.modelData.icon; filled: true; font.pixelSize: 26; color: Look.primary } }
                    Words { width: parent.width - 72; anchors.verticalCenter: parent.verticalCenter; text: T.t(point.modelData.text); weight: 500; font.pixelSize: 18 }
                }
            }
            // Without choices the new ISO is the one that is here already.
            Rectangle {
                readonly property var here: L.drive === "image" ? L.images.find(i => i.path === L.image && !i.filled) : undefined
                id: same
                visible: !!here
                width: parent.width; height: why.height + 36; radius: 22; color: Look.card
                Symbol { id: note; x: 20; y: 18; icon: "info"; filled: true; color: Look.primary }
                Column {
                    id: why
                    anchors { left: note.right; leftMargin: 14; right: parent.right; rightMargin: 20; top: parent.top; topMargin: 18 }
                    spacing: 4
                    Words { width: parent.width; text: T.t("same_iso"); weight: 650; font.pixelSize: 16 }
                    Words { width: parent.width; text: T.t("same_iso_more", same.here?.file ?? ""); color: Look.soft }
                    Item { width: 1; height: 6 }
                    Action { kind: "tint"; icon: "folder_open"; text: T.t("open_folder"); onClicked: L.showFile(same.here.path) }
                }
            }
        }
        Column {
            id: head
            visible: !L.plain
            width: parent.width; topPadding: 8; spacing: 4
            Words { id: along; width: parent.width; text: T.t("along"); weight: 650; font.pixelSize: 24 }
            Words { width: parent.width; visible: L.looking || !root.notice; text: L.looking ? T.t("looking") : T.t("along_more"); color: Look.soft }
            Item {
                visible: !L.looking && !!root.notice
                width: parent.width; height: said.height + 18
                Rectangle {
                    y: 4; width: parent.width; height: said.height + 14; radius: 16; color: Look.card
                    Symbol { id: about; x: 16; anchors.verticalCenter: parent.verticalCenter; icon: "translate"; font.pixelSize: 20; color: Look.soft }
                    Words { id: said; anchors { left: about.right; leftMargin: 12; right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter } text: root.notice; font.pixelSize: 14; color: Look.soft }
                    Tap { label: root.notice; onPressedOn: root.otherLanguage() }
                }
            }
        }
        // Beside the title, in the middle of its height, so nothing moves.
        Busy { x: along.implicitWidth + 24; y: along.y + (along.height - height) / 2 + 1; width: parent.width - x; on: !L.plain && (L.looking || L.searching) }
        Grid {
            id: grid
            visible: !L.plain
            anchors { left: parent.left; right: parent.right; top: head.bottom; bottom: wide.visible ? wide.top : parent.bottom; topMargin: 16; bottomMargin: wide.visible ? 12 : 0 }
            spacing: 12
            // A large window gets more of them beside each other, not wider ones, and the last row as full as it can be.
            readonly property int most: Math.floor((width + 12) / 282)
            readonly property bool large: most > 3
            readonly property int few: width > 560 ? 3 : 2
            readonly property var extra: root.printer.value ? [root.printer] : []
            readonly property bool room: root.tiles.length % few > 0
            readonly property bool together: large || root.tiles.length <= 2 * few  // few things: then a row below them would leave a hole
            readonly property var all: together ? [...root.tiles, ...extra, ...root.wides] : room ? [...root.tiles, ...extra] : root.tiles
            readonly property var below: together ? [] : room ? root.wides : [...extra, ...root.wides]
            columns: {
                if (!large) return few
                if (all.length <= most) return Math.max(1, all.length)
                let best = most, full = 0
                for (let n = most; n > 3 && (width + 12) / n - 12 <= 400; n--) {
                    const last = (all.length % n || n) / n
                    if (last > full) { best = n; full = last }
                }
                return best
            }
            readonly property int rows_: Math.max(3, Math.ceil(all.length / columns))
            Repeater {
                model: grid.all.length
                Tile {
                    required property int index
                    readonly property var modelData: grid.all[index] ?? root.nothing
                    arrived: root.arrived(index)
                    width: Math.min(400, (grid.width - (grid.columns - 1) * 12) / grid.columns)
                    height: Math.min(168, (grid.height - (grid.rows_ - 1) * 12) / grid.rows_)
                    what: modelData
                    on: !modelData.stuck && !L.off.includes(modelData.key)
                    onMore: printers.open()
                    onToggled: on => modelData.stuck ? printers.open() : L.take(modelData.key, on)
                }
            }
        }
        Row {
            id: wide
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: 64; spacing: 12
            visible: !L.plain && grid.below.length > 0
            Repeater {
                model: grid.below.length
                Tile {
                    required property int index
                    readonly property var modelData: grid.below[index] ?? root.nothing
                    arrived: root.arrived(grid.all.length + index)
                    width: (wide.width - (grid.below.length - 1) * 12) / grid.below.length; height: 64
                    what: modelData
                    on: !modelData.stuck && !L.off.includes(modelData.key)
                    onMore: printers.open()
                    onToggled: on => modelData.stuck ? printers.open() : L.take(modelData.key, on)
                }
            }
        }
    }
}
