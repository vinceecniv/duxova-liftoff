import QtQuick

// A button. kind: "main", "tint", "card", "plain" or "danger".
Rectangle {
    id: root
    property string text
    property string icon
    property string kind: "main"
    property bool large: false
    signal clicked()

    readonly property color ink: ({ main: Look.primaryInk, danger: Look.errorInk, tint: Look.tintInk, card: Look.text, plain: Look.primary })[kind]
    implicitWidth: row.implicitWidth + (large ? 64 : 40)
    implicitHeight: large ? 60 : 44
    radius: tap.pressed ? 14 : height / 2
    color: ({ main: Look.primary, danger: Look.error, tint: Look.tint, card: Look.surface, plain: "transparent" })[kind]
    opacity: enabled ? 1 : 0.4
    Behavior on opacity { NumberAnimation { duration: Look.quick } }
    Behavior on radius { NumberAnimation { duration: Look.quick; easing.type: Easing.OutCubic } }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 10
        Rocket { visible: root.icon === "liftoff"; single: true; width: root.large ? 26 : 21; body: root.ink; anchors.verticalCenter: parent.verticalCenter }
        Symbol { visible: root.icon && root.icon !== "liftoff"; icon: root.icon; color: root.ink; filled: true; font.pixelSize: root.large ? 26 : 20; anchors.verticalCenter: parent.verticalCenter }
        Words { text: root.text; color: root.ink; weight: 600; font.pixelSize: root.large ? 18 : 15; wrapMode: Text.NoWrap; anchors.verticalCenter: parent.verticalCenter }
    }
    Tap { id: tap; ink: root.ink; label: root.text; onPressedOn: root.clicked() }
}
