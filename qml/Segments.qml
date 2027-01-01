import QtQuick

// A few choices next to each other. options: [{ value, text }]
Rectangle {
    id: root
    property var options: []
    property var value
    property int room: 32   // around each text
    signal chosen(var value)

    implicitWidth: row.implicitWidth + 8
    implicitHeight: 44
    radius: height / 2
    color: Look.raised

    Row {
        id: row
        x: 4; y: 4
        Repeater {
            model: root.options
            Rectangle {
                id: one
                required property var modelData
                readonly property bool on: modelData.value === root.value
                width: label.implicitWidth + root.room
                height: root.height - 8
                radius: height / 2
                color: on ? Look.primary : "transparent"
                Behavior on color { ColorAnimation { duration: Look.quick } }
                Words { id: label; anchors.centerIn: parent; text: one.modelData.text; wrapMode: Text.NoWrap; weight: 500; font.pixelSize: 14; color: one.on ? Look.primaryInk : Look.soft }
                Tap { label: one.modelData.text; Accessible.role: Accessible.RadioButton; Accessible.checked: one.on; onPressedOn: root.chosen(one.modelData.value) }
            }
        }
    }
}
