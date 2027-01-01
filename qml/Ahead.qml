import QtQuick

// Something to read while it works, two minutes of it: first what is useful now, then what is coming.
Rectangle {
    id: root
    property int at: 0
    readonly property var all: [
        { name: "brave", icon: "favorite" }, { name: "files", icon: "drive_file_move" }, { name: "try", icon: "explore" },
        { name: "space", icon: "search" }, { name: "strip", icon: "view_column" }, { name: "colors", icon: "palette" },
        { name: "overview", icon: "grid_view" }, { name: "apps", icon: "apps" }, { name: "shell", icon: "dashboard" }, { name: "layers", icon: "layers" },
        { name: "undo", icon: "history" }, { name: "clipboard", icon: "content_paste" }, { name: "games", icon: "sports_esports" }
    ].filter(s => s.name !== "files" || L.drive !== "image")
    readonly property var now: all[at % all.length]
    width: 440; height: 416; radius: 36
    color: Look.surface

    function turn(to) {
        if (to !== at) { next = to; change.restart(); wait.restart() }
    }
    property int next: 0
    SequentialAnimation {
        id: change
        ParallelAnimation {
            NumberAnimation { target: page; property: "opacity"; to: 0; duration: Look.quick }
            NumberAnimation { target: page; property: "slide"; to: -24; duration: Look.quick; easing.type: Easing.InCubic }
        }
        ScriptAction { script: { root.at = root.next; page.slide = 24 } }
        ParallelAnimation {
            NumberAnimation { target: page; property: "opacity"; to: 1; duration: Look.calm }
            NumberAnimation { target: page; property: "slide"; to: 0; duration: Look.calm; easing.type: Easing.OutCubic }
        }
    }
    // Long enough to read it, and longer for who moves the pointer over it. One that was left there does not stop it.
    Timer { id: wait; interval: 10000; repeat: true; running: root.visible; onTriggered: root.turn((root.at + 1) % root.all.length) }
    HoverHandler { onPointChanged: if (hovered) wait.restart() }

    Column {
        id: page
        property real slide: 0
        x: 36 + slide; y: 36; width: parent.width - 72
        spacing: 14
        Blob {
            width: 96; waves: 8; color: Look.tint
            Symbol { anchors.centerIn: parent; icon: root.now.icon; filled: true; color: Look.primary; font.pixelSize: 46 }
        }
        Item { width: 1; height: 2 }
        Words { width: parent.width; text: T.t("ahead_" + root.now.name); weight: 700; font.pixelSize: 26 }
        Words { width: parent.width; text: T.t("ahead_" + root.now.name + "_more"); color: Look.soft; font.pixelSize: 16; lineHeight: 1.15 }
    }
    Row {
        anchors { left: parent.left; leftMargin: 28; bottom: parent.bottom; bottomMargin: 22 }
        Repeater {
            model: root.all.length
            Item {
                id: dot
                required property int index
                readonly property bool on: index === root.at % root.all.length
                width: mark.width + 12; height: 28
                Rectangle {
                    id: mark
                    anchors.centerIn: parent
                    width: dot.on ? 26 : 8; height: 8; radius: 4
                    color: dot.on ? Look.primary : Look.line
                    Behavior on width { NumberAnimation { duration: Look.calm; easing.type: Easing.OutCubic } }
                }
                Tap { radius: 14; label: T.t("ahead_" + root.all[dot.index].name); onPressedOn: root.turn(dot.index) }
            }
        }
    }
}
