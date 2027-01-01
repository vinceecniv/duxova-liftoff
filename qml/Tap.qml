import QtQuick

// What every surface that can be pressed does: pointer, keys, hover and focus.
MouseArea {
    id: root
    property color ink: Look.text
    property real radius: parent.radius ?? 0
    property string label
    signal pressedOn()

    anchors.fill: parent
    hoverEnabled: true
    cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
    activeFocusOnTab: enabled
    onClicked: pressedOn()
    Keys.onSpacePressed: pressedOn()
    Keys.onReturnPressed: pressedOn()
    Keys.onEnterPressed: pressedOn()
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.onPressAction: pressedOn()

    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: root.ink
        opacity: !root.enabled ? 0 : root.pressed ? 0.12 : root.containsMouse ? 0.07 : 0
        Behavior on opacity { NumberAnimation { duration: Look.quick } }
    }
    Rectangle {
        anchors.fill: parent
        anchors.margins: -3
        radius: root.radius + 3
        color: "transparent"
        border.width: 2
        border.color: Look.primary
        visible: root.activeFocus && root.keys
    }
    // Only for who uses the keyboard.
    property bool keys: false
    onActiveFocusChanged: keys = activeFocus && !containsMouse
}
