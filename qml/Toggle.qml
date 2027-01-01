import QtQuick

Rectangle {
    id: root
    property bool on: false
    property string label
    signal toggled(bool on)

    implicitWidth: 52
    implicitHeight: 32
    radius: 16
    color: on ? Look.primary : Look.high
    border.width: on ? 0 : 2
    border.color: Look.line
    Behavior on color { ColorAnimation { duration: Look.quick } }

    Rectangle {
        readonly property int size: root.on ? 24 : 16
        width: size; height: size; radius: size / 2
        anchors.verticalCenter: parent.verticalCenter
        x: root.on ? root.width - width - 4 : 8
        color: root.on ? Look.primaryInk : Look.soft
        Behavior on x { NumberAnimation { duration: Look.quick; easing.type: Easing.OutCubic } }
        Symbol { anchors.centerIn: parent; visible: root.on; icon: "check"; color: Look.primary; font.pixelSize: 16; font.weight: 600 }
    }
    Tap { label: root.label; Accessible.role: Accessible.CheckBox; Accessible.checked: root.on; onPressedOn: root.toggled(!root.on) }
}
