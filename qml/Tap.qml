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
    onPressed: mouse => ripple.start(mouse.x, mouse.y)
    Keys.onSpacePressed: byKey()
    Keys.onReturnPressed: byKey()
    Keys.onEnterPressed: byKey()
    function byKey() { ripple.start(width / 2, height / 2); pressedOn() }
    Accessible.role: Accessible.Button
    Accessible.name: label
    Accessible.onPressAction: pressedOn()

    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: root.ink
        opacity: !root.enabled ? 0 : root.containsMouse || root.pressed ? 0.07 : 0
        Behavior on opacity { NumberAnimation { duration: Look.quick } }
    }
    Loader {
        id: ripple
        property point from
        function start(x, y) { active = false; from = Qt.point(x, y); active = true }
        anchors.fill: parent
        active: false
        sourceComponent: Ripple { ink: root.ink; radius: root.radius; from: ripple.from; held: root.pressed; onOver: ripple.active = false }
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
