import QtQuick
import QtQuick.Controls.Basic as C
import QtQuick.Dialogs

// Everything, for who wants it. Each part has one page; nothing here is needed.
Item {
    id: root
    property string section: "system"
    readonly property var a: L.answers
    readonly property var sections: [
        { key: "system", icon: "language", accent: "blue", from: "language" }, { key: "account", icon: "person", accent: "purple", from: "account" }, { key: "wifi", icon: "wifi", accent: "teal", from: "wifi" },
        { key: "looks", icon: "palette", accent: "pink", from: "theme" }, { key: "screens", icon: "desktop_windows", accent: "blue", from: "screens" }, { key: "power", icon: "bedtime", accent: "yellow", from: "power" },
        ...(a.printers?.length ? [{ key: "printers", icon: "print", accent: "purple", from: "printers" }] : []),
        { key: "extras", icon: "extension", accent: "green", from: "extras" }, { key: "install", icon: "hard_drive", accent: "orange" }]
    signal aboutPrinters()
    property var tiles: []  // of the simple page: what is there of each thing
    readonly property string version: { const v = L.releases[L.image]?.version ?? L.images.find(i => i.path === L.image)?.version; return v ? "Duxova " + v : "" }
    function chosen(key) { return L.off.includes(key) ? Look.without(key) : tiles.find(t => t.key === key)?.value ?? "" }
    readonly property var times: [0, 1, 2, 3, 5, 10, 15, 20, 30, 60, 90, 120, 180].map(m => ({ value: m, text: m ? T.t("minutes", m) : T.t("never") }))

    function near(minutes) { return minutes > 0 ? times.slice(1).reduce((b, t) => Math.abs(t.value - minutes) < Math.abs(b.value - minutes) ? t : b).value : 0 }

    // A line with a name and something to change.
    component Line: Item {
        id: line
        property string text
        property string more
        property string off              // what this line takes along, with a switch
        property bool under: false       // no switch of its own, in line with those that have one
        default property alias content: slot.data
        width: parent.width
        height: Math.max(64, names.height + 24, slot.childrenRect.height + 18)
        Column {
            id: names
            anchors { left: parent.left; leftMargin: 20; right: slot.left; rightMargin: 16; verticalCenter: parent.verticalCenter }
            Words { width: parent.width; text: line.text; weight: 500 }
            Words { width: parent.width; text: line.more; visible: text; font.pixelSize: 13; color: Look.soft }
        }
        Item { id: slot; anchors { right: take.visible ? take.left : parent.right; rightMargin: take.visible ? 14 : line.under ? 86 : 20; verticalCenter: parent.verticalCenter } width: childrenRect.width; height: childrenRect.height; opacity: line.off && L.off.includes(line.off) ? 0.4 : 1 }
        Toggle { id: take; visible: line.off; anchors { right: parent.right; rightMargin: 20; verticalCenter: parent.verticalCenter } label: line.text; on: !L.off.includes(line.off); onToggled: on => L.take(line.off, on) }
    }
    component Card: Rectangle {
        default property alias content: inside.data
        width: parent.width
        height: inside.height + 12
        radius: 26
        color: Look.card
        Column { id: inside; y: 6; width: parent.width }
    }

    // As in the settings of Dux Shell and the app of Duxova; the second line says what is chosen.
    Column {
        id: rail
        width: root.width > 1000 ? 288 : 250; spacing: 2
        Repeater {
            id: tabs
            model: root.sections
            Rectangle {
                id: tab
                required property var modelData
                required property int index
                readonly property bool on: root.section === modelData.key
                readonly property var pair: Look.accents[modelData.accent]
                readonly property string hint: modelData.from ? root.chosen(modelData.from) : root.version
                property real high: on || index === 0 ? 22 : 5
                property real low: on || index === root.sections.length - 1 ? 22 : 5
                width: rail.width; height: Math.min(58, (root.height - 2 * (root.sections.length - 1)) / root.sections.length)
                topLeftRadius: high; topRightRadius: high; bottomLeftRadius: low; bottomRightRadius: low
                color: on ? Look.tint : Look.card
                Behavior on high { NumberAnimation { duration: Look.quick; easing.type: Easing.OutCubic } }
                Behavior on low { NumberAnimation { duration: Look.quick; easing.type: Easing.OutCubic } }
                Behavior on color { ColorAnimation { duration: Look.quick } }
                Rectangle {
                    id: badge
                    x: 16; anchors.verticalCenter: parent.verticalCenter; width: 36; height: 36; radius: 18; color: tab.pair[0]
                    Symbol { anchors.centerIn: parent; icon: tab.modelData.icon; filled: tab.on; font.pixelSize: 20; color: tab.pair[1] }
                }
                Column {
                    anchors { left: badge.right; leftMargin: 12; right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter }
                    spacing: 1
                    Words { width: parent.width; text: T.t("part_" + tab.modelData.key); weight: 550; font.pixelSize: 15; color: tab.on ? Look.tintInk : Look.text; elide: Text.ElideRight; wrapMode: Text.NoWrap }
                    Words { width: parent.width; visible: text; text: tab.hint; font.pixelSize: 13; color: tab.on ? Look.tintInk : Look.soft; elide: Text.ElideRight; wrapMode: Text.NoWrap }
                }
                Tap { radius: Math.max(tab.high, tab.low); label: T.t("part_" + tab.modelData.key); Accessible.role: Accessible.PageTab; onPressedOn: root.section = tab.modelData.key }
            }
        }
    }

    Flickable {
        id: flick
        anchors { left: rail.right; leftMargin: 28; right: parent.right; top: parent.top; bottom: parent.bottom }
        contentHeight: page.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        C.ScrollBar.vertical: C.ScrollBar { }
        Loader { id: page; width: flick.width; sourceComponent: ({ system: system, account: account, wifi: wifi, looks: looks, screens: screens, power: power, printers: printers, extras: extras, install: install })[root.section]; onLoaded: flick.contentY = 0 }
    }

    Component {
        id: system
        Column {
            spacing: 14
            Card {
                Line { text: T.t("language"); more: Look.shellNotice(root.a); off: "language"; Picker { label: T.t("language"); width: 280; options: L.languages().map(l => ({ value: l, text: L.localeName(l) })); value: root.a.system?.language; onChosen: v => L.set("system.language", v) } }
                Line { under: true; text: T.t("time_zone"); Picker { label: T.t("time_zone"); width: 280; options: L.timeZones().map(z => ({ value: z, text: z.replace(/_/g, " ") })); value: root.a.system?.time_zone; onChosen: v => L.set("system.time_zone", v) } }
                Line { under: true; text: T.t("clock"); Segments { options: [{ value: "24h", text: "24:00" }, { value: "12h", text: "12:00" }]; value: root.a.settings?.clock; onChosen: v => L.set("settings.clock", v) } }
                Line { under: true; text: T.t("temperature"); Segments { options: [{ value: "celsius", text: "°C" }, { value: "fahrenheit", text: "°F" }]; value: root.a.settings?.temperature; onChosen: v => L.set("settings.temperature", v) } }
            }
            Card {
                Line { text: T.t("keyboard"); off: "keyboard"; Picker { label: T.t("keyboard"); width: 280; options: T.keyboards(); value: (root.a.system?.keyboard?.layout ?? "") + "+" + (root.a.system?.keyboard?.variant ?? ""); onChosen: v => L.set("system.keyboard", { layout: v.split("+")[0], variant: v.split("+")[1] }) } }
                Line { text: T.t("hostname"); off: "hostname"; Entry { label: T.t("hostname"); width: 280; text: root.a.system?.hostname ?? ""; hint: "duxova"; wrong: text && !/^[a-z0-9]([a-z0-9-]{0,61}[a-z0-9])?$/.test(text); onEdited: t => L.set("system.hostname", t || null) } }
            }
        }
    }
    Component {
        id: account
        Column {
            spacing: 14
            Card {
                Line { text: T.t("full_name"); off: "account"; Entry { label: T.t("full_name"); width: 280; text: root.a.user?.full_name ?? ""; onEdited: t => L.set("user.full_name", t || null) } }
                Line { under: true; text: T.t("account_name"); more: T.t("account_name_more"); Entry { label: T.t("account_name"); width: 280; text: root.a.user?.name ?? ""; wrong: text && !L.goodAccountName(text); onEdited: t => L.set("user.name", t || null) } }
                Line { under: true; text: T.t("password"); more: T.t(Look.weak(L.password) ? "password_weak" : "password_more"); Entry { label: T.t("password"); width: 280; secret: true; hint: T.t("later"); text: L.password; onEdited: t => L.password = t } }
            }
            Card {
                Line {
                    text: T.t("picture"); off: "picture"
                    Row {
                        spacing: 12
                        Photo { width: 46; height: 46; file: L.files.picture ?? "" }
                        Action { kind: "tint"; text: T.t("choose"); onClicked: { images.what = "picture"; images.open() } }
                    }
                }
            }
        }
    }
    Component {
        id: wifi
        Column {
            spacing: 14
            Card {
                Line { text: T.t("wifi"); more: T.t("wifi_more"); off: "wifi" }
            }
            Card {
                visible: !L.off.includes("wifi")
                Repeater {
                    model: (root.a.wifi ?? []).length
                    Line {
                        id: network
                        required property int index
                        readonly property var n: root.a.wifi[index] ?? {}
                        text: n.added ? "" : n.name ?? ""
                        readonly property bool tooShort: !!n.take && n.security !== "open" && !!n.password && n.password.length < 8  // a rule of Wi-Fi itself
                        more: tooShort ? T.t("wifi_short") : n.added ? "" : T.t("security_" + (n.security ?? "wpa"))
                        Row {
                            spacing: 12
                            Entry { width: 180; visible: !!network.n.added; label: T.t("network"); hint: T.t("network"); Component.onCompleted: text = network.n.name ?? ""; onEdited: t => L.setNetwork(network.index, "name", t) }
                            Entry { width: 210; visible: network.n.security !== "open" && !!network.n.take; label: T.t("password"); hint: network.n.added ? T.t("password") : T.t("as_now"); secret: true; Component.onCompleted: text = network.n.password ?? ""; wrong: text.length > 0 && text.length < 8; onEdited: t => L.setNetwork(network.index, "password", t) }
                            Toggle { anchors.verticalCenter: parent.verticalCenter; label: network.n.name ?? ""; on: !!network.n.take; onToggled: on => L.setNetwork(network.index, "take", on) }
                        }
                    }
                }
                Item { width: parent.width; height: 60; Action { x: 12; anchors.verticalCenter: parent.verticalCenter; kind: "plain"; icon: "add"; text: T.t("add_network"); onClicked: L.setNetwork((root.a.wifi ?? []).length, "added", true) } }
            }
        }
    }
    Component {
        id: looks
        Column {
            spacing: 14
            Card {
                Line { text: T.t("theme"); off: "theme"; Segments { options: [{ value: "light", text: T.t("light") }, { value: "dark", text: T.t("dark") }, { value: "auto", text: T.t("auto") }]; value: root.a.settings?.theme; onChosen: v => L.set("settings.theme", v) } }
                Line {
                    text: T.t("wallpaper"); off: "wallpaper"
                    Row {
                        spacing: 12
                        Photo { width: 82; height: 46; file: L.files.wallpaper ?? "" }
                        Action { kind: "tint"; text: T.t("choose"); onClicked: { images.what = "wallpaper"; images.open() } }
                    }
                }
            }
            Card {
                visible: !!root.a.dux_shell
                Line { text: T.t("shell"); more: T.t("shell_more"); off: "dux_shell" }
            }
            Card {
                Line { text: T.t("desktop"); more: T.t("desktop_more"); Picker { label: T.t("desktop"); width: 220; empty: T.t("later"); options: [{ value: "", text: T.t("later") }, ...["Niri", "Hyprland", "Mango", "Sway", "labwc", "Scroll", "Miracle", "Umbriel"].map(w => ({ value: w.toLowerCase(), text: w }))]; value: root.a.desktop?.window_manager ?? ""; onChosen: v => L.set("desktop.window_manager", v || null) } }
            }
        }
    }
    Component {
        id: screens
        Column {
            spacing: 14
            Card { Line { text: T.t("screens"); more: T.t("screens_more"); off: "screens" } }
            Rectangle {
                id: map
                width: parent.width; height: 240; radius: 26; color: Look.card
                visible: !L.off.includes("screens") && (root.a.screens ?? []).length > 0
                readonly property var all: root.a.screens ?? []
                readonly property real west: Math.min(...all.map(s => s.position[0]))
                readonly property real north: Math.min(...all.map(s => s.position[1]))
                readonly property real wide: Math.max(...all.map(s => s.position[0] + s.size[0])) - west
                readonly property real high: Math.max(...all.map(s => s.position[1] + s.size[1])) - north
                readonly property real zoom: Math.min((width - 60) / wide, (height - 50) / high)
                Repeater {
                    model: map.all
                    Rectangle {
                        id: one
                        required property var modelData
                        x: (map.width - map.wide * map.zoom) / 2 + (modelData.position[0] - map.west) * map.zoom + 3
                        y: (map.height - map.high * map.zoom) / 2 + (modelData.position[1] - map.north) * map.zoom + 3
                        width: modelData.size[0] * map.zoom - 6; height: modelData.size[1] * map.zoom - 6
                        radius: 12; color: Look.tint; border.width: 2; border.color: Look.primary
                        Column {
                            anchors.centerIn: parent; width: parent.width - 16
                            Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: one.modelData.name || one.modelData.id; weight: 600; color: Look.tintInk; elide: Text.ElideRight; wrapMode: Text.NoWrap }
                            Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; text: one.modelData.size.join(" × "); font.pixelSize: 13; color: Look.soft; elide: Text.ElideRight; wrapMode: Text.NoWrap }
                        }
                    }
                }
            }
            Card {
                visible: map.visible
                Repeater {
                    model: map.all.length
                    Line {
                        id: screen
                        required property int index
                        readonly property var s: map.all[index] ?? {}
                        text: s.name || s.id || ""
                        more: T.t("scale")
                        Picker { label: T.t("scale"); width: 130; options: [1, 1.25, 1.5, 1.75, 2, 2.5, 3].map(v => ({ value: v, text: v * 100 + "%" })); value: screen.s.scale; empty: Math.round((screen.s.scale ?? 1) * 100) + "%"; onChosen: v => L.set("screens", map.all.map((o, i) => i === screen.index ? Object.assign({}, o, { scale: v }) : o)) }
                    }
                }
            }
        }
    }
    Component {
        id: power
        Column {
            id: powers
            spacing: 14
            Card { Line { text: T.t("power"); more: T.t("power_more"); off: "power" } }
            Repeater {
                model: L.facts.laptop ? ["plugged_in", "battery"] : ["plugged_in"]
                Card {
                    id: kind
                    required property string modelData
                    visible: !L.off.includes("power")
                    Words { x: 20; topPadding: 10; text: T.t(kind.modelData); color: Look.primary; weight: 600; font.pixelSize: 14; visible: !!L.facts.laptop }
                    Repeater {
                        model: ["screen_off", "lock", "sleep"]
                        Line {
                            id: time
                            required property string modelData
                            readonly property var now: root.a.settings?.power?.[kind.modelData]?.[modelData]
                            text: T.t(modelData)
                            Picker { label: time.text; width: 180; options: root.times; empty: T.t("default"); value: time.now === undefined ? undefined : root.near(time.now); onChosen: v => L.set("settings.power." + kind.modelData + "." + time.modelData, v) }
                        }
                    }
                }
            }
        }
    }
    Component {
        id: printers
        Column {
            spacing: 14
            Card {
                Line { text: T.t("printers"); more: T.t("printers_more"); off: "printers" }
                Item { width: parent.width; height: 56; Action { kind: "plain"; icon: "info"; text: T.t("printers_what"); onClicked: root.aboutPrinters() } }
            }
            Card {
                visible: !L.off.includes("printers")
                Repeater {
                    model: (root.a.printers ?? []).length
                    Line {
                        id: printer
                        required property int index
                        readonly property var p: root.a.printers[index] ?? {}
                        text: p.name ?? ""
                        more: T.t("printer_" + (p.state ?? "try")) + (p.default ? " · " + T.t("printer_default") : "")
                        Toggle { visible: !Look.byHand(printer.p); label: printer.text; on: !!printer.p.take; onToggled: on => L.set("printers", root.a.printers.map((o, i) => i === printer.index ? Object.assign({}, o, { take: on }) : o)) }
                    }
                }
            }
        }
    }
    Component {
        id: extras
        Column {
            id: wishes
            spacing: 14
            readonly property var chosen: root.a.extras ?? []
            function choose(key, on) { L.set("extras", on ? [...chosen, key] : chosen.filter(e => e !== key)) }
            Card { Line { text: T.t("extras"); more: T.t("extras_more"); off: "extras" } }
            Card {
                visible: !L.off.includes("extras")
                Repeater {
                    model: ["gaming", "input", "backup", "tailscale"]
                    Line {
                        id: extra
                        required property string modelData
                        text: T.t("extra_" + modelData); more: T.t("extra_" + modelData + "_more")
                        Toggle { visible: extra.modelData !== "input"; label: extra.text; on: wishes.chosen.includes(extra.modelData); onToggled: on => wishes.choose(extra.modelData, on) }
                        Row {
                            visible: extra.modelData === "input"; spacing: 8
                            Repeater {
                                model: extra.modelData === "input" ? ["input-zh", "input-ja", "input-ko"] : []
                                Action { required property string modelData; readonly property bool on: wishes.chosen.includes(modelData); kind: on ? "main" : "tint"; text: T.t("name_" + modelData); onClicked: wishes.choose(modelData, !on) }
                            }
                        }
                    }
                }
            }
        }
    }
    Component {
        id: install
        Column {
            id: installs
            spacing: 14
            readonly property var encrypt: root.a.disk?.encrypt
            Card {
                Line { text: T.t("encrypt"); more: T.t("encrypt_more"); Segments { options: [{ value: "", text: T.t("later") }, { value: true, text: T.t("yes") }, { value: false, text: T.t("no") }]; value: installs.encrypt ?? ""; onChosen: v => L.set("disk.encrypt", v === "" ? null : v) } }
                Line { visible: installs.encrypt !== false; text: T.t("passphrase"); more: T.t(Look.weak(L.passphrase) ? "password_weak" : L.drive === "image" ? "passphrase_more" : "passphrase_fine"); Entry { label: T.t("passphrase"); width: 260; secret: true; hint: T.t("later"); text: L.passphrase; onEdited: t => L.passphrase = t } }
                Line { visible: L.drive === "image"; text: T.t("unattended"); more: T.t("unattended_more"); Toggle { label: T.t("unattended"); on: !!root.a.unattended; onToggled: on => { L.set("unattended", on); L.set("disk.erase", on || null) } } }
            }
            Card {
                Repeater {
                    model: [...Object.keys(L.releases), ...L.images]
                    Line {
                        id: iso
                        required property var modelData
                        readonly property bool remote: typeof modelData === "string"
                        readonly property string value: remote ? modelData : modelData.path
                        text: remote ? "Duxova " + L.releases[modelData].version + " · " + T.t("channel_" + modelData) : modelData.file
                        more: remote ? T.t("will_download", L.sizeText(L.releases[modelData].size)) : T.t("is_here")
                        Symbol { icon: L.image === iso.value ? "radio_button_checked" : "radio_button_unchecked"; color: L.image === iso.value ? Look.primary : Look.soft; MouseArea { anchors { fill: parent; margins: -12 } cursorShape: Qt.PointingHandCursor; onClicked: L.chooseImage(iso.value) } }
                    }
                }
                Item { width: parent.width; height: 60; Action { x: 12; anchors.verticalCenter: parent.verticalCenter; kind: "plain"; icon: "folder_open"; text: T.t("choose_iso"); onClicked: isoPick.open() } }
            }
        }
    }
    FileDialog { id: isoPick; nameFilters: ["ISO (*.iso)"]; onAccepted: L.addImage(selectedFile) }
    FileDialog { id: images; property string what; nameFilters: ["JPEG, PNG, WebP (*.jpg *.jpeg *.png *.webp)"]; onAccepted: L.setFile(what, selectedFile) }
}
