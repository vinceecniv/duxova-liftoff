import QtQuick

// One thing that goes along, or not.
Rectangle {
    id: root
    property var what
    property bool on: true
    readonly property bool low: height < 108
    readonly property int side: low ? Math.min(44, height - 12) : height < 117 ? 40 : 44  // of the picture
    signal toggled(bool on)
    radius: on ? 26 : 18
    color: on ? Look.tint : Look.card
    Behavior on color { ColorAnimation { duration: Look.quick } }
    Behavior on radius { NumberAnimation { duration: Look.quick } }

    Rectangle {
        x: 16; y: root.low ? (root.height - height) / 2 : root.side === 44 ? 16 : 12; width: root.side; height: root.side
        radius: root.side * 0.32
        color: root.on ? Look.primary : Look.high
        Symbol { anchors.centerIn: parent; icon: root.what.icon; filled: root.on; color: root.on ? Look.primaryInk : Look.soft; visible: !image.visible }
        Photo { id: image; anchors.fill: parent; file: root.what.image ?? ""; around: root.color; opacity: root.on ? 1 : 0.5 }
    }
    Symbol {
        anchors { right: parent.right; rightMargin: 16 }
        id: mark
        y: root.low ? (root.height - height) / 2 : 18
        icon: root.on ? "check_circle" : "circle"
        filled: root.on
        color: root.on ? Look.primary : Look.line
    }
    Column {
        x: root.low ? 74 : 16
        y: root.low ? (root.height - height) / 2 : root.height - height - (root.side === 44 ? 14 : 12)
        width: (root.low ? mark.x - 8 : root.width - 16) - x
        spacing: 1
        opacity: root.on ? 1 : 0.65
        Words { width: parent.width; text: root.what.text; weight: 600; color: root.on ? Look.tintInk : Look.text; elide: Text.ElideRight; wrapMode: Text.NoWrap }
        Words { width: parent.width; text: root.on ? root.what.value : T.t(["language", "keyboard", "account"].includes(root.what.key) ? "off_asked" : root.what.key === "wifi" ? "off_later" : "off_default"); font.pixelSize: 13; color: Look.soft; elide: Text.ElideRight; wrapMode: Text.NoWrap }
    }
    Tap { label: root.what.text + ": " + root.what.value; Accessible.role: Accessible.CheckBox; Accessible.checked: root.on; onPressedOn: root.toggled(!root.on) }
}
