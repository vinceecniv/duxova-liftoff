import QtQuick

// What the title bar of the system does elsewhere: two buttons, and edges to resize it. As in the apps of Dux, and the same on every system.
Item {
    id: root
    required property var window
    property color ink: Look.soft
    readonly property bool whole: window.visibility === Window.Maximized || window.visibility === Window.FullScreen
    readonly property real room: buttons.width  // what the top bar leaves free for it
    function turn() { if (whole) window.showNormal(); else window.showMaximized() }

    Row {
        id: buttons
        anchors { right: parent.right; rightMargin: 12 }  // the cross itself ends where the page does
        y: 18; spacing: 2
        Repeater {
            model: [{ icon: root.whole ? "fullscreen_exit" : "fullscreen", text: T.t(root.whole ? "restore" : "maximize") }, { icon: "close", text: T.t("close") }]
            Item {
                id: button
                required property var modelData
                required property int index
                width: 40; height: 40
                Symbol { anchors.centerIn: parent; icon: button.modelData.icon; font.pixelSize: 22; color: root.ink }
                Tap { radius: 20; ink: root.ink; label: button.modelData.text; onPressedOn: button.index ? root.window.close() : root.turn() }
            }
        }
    }
    // Where windows lie on top of each other an edge is needed; the others draw one themselves.
    Rectangle { anchors.fill: parent; visible: !L.tiling && !root.whole; color: "transparent"; border.color: Qt.alpha(root.ink, 0.3) }
    // The four edges, and then the corners on top of them.
    Repeater {
        model: root.whole ? [] : [Qt.TopEdge, Qt.BottomEdge, Qt.LeftEdge, Qt.RightEdge, Qt.TopEdge | Qt.LeftEdge, Qt.BottomEdge | Qt.RightEdge, Qt.TopEdge | Qt.RightEdge, Qt.BottomEdge | Qt.LeftEdge]
        MouseArea {
            required property int modelData
            required property int index
            readonly property bool atTop: modelData & Qt.TopEdge
            readonly property bool atBottom: modelData & Qt.BottomEdge
            readonly property bool atLeft: modelData & Qt.LeftEdge
            readonly property bool atRight: modelData & Qt.RightEdge
            readonly property int thick: index < 4 ? 6 : 12
            x: atRight ? root.width - width : 0; y: atBottom ? root.height - height : 0
            width: atLeft || atRight ? thick : root.width; height: atTop || atBottom ? thick : root.height
            cursorShape: index < 2 ? Qt.SizeVerCursor : index < 4 ? Qt.SizeHorCursor : index < 6 ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor
            onPressed: root.window.startSystemResize(modelData)
        }
    }
}
