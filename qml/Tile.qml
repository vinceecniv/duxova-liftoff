import QtQuick

// One thing that goes along, or not.
Rectangle {
    id: root
    property var what
    property bool on: true
    property real arrived: 1  // from 0 to 1
    opacity: arrived
    scale: 0.92 + 0.08 * arrived
    transform: Translate { y: 20 * (1 - root.arrived) }
    readonly property bool low: height < 108
    readonly property bool slim: low && width < 230  // three beside each other
    readonly property int side: slim ? 36 : low ? Math.min(44, height - 12) : height < 117 ? 40 : 44  // of the picture
    signal toggled(bool on)
    signal more()  // the "i", for what has something to explain
    radius: tap.pressed ? 14 : on ? 26 : 18
    color: on ? Look.tint : Look.card
    Behavior on color { ColorAnimation { duration: Look.quick } }
    Behavior on radius { NumberAnimation { duration: Look.quick } }

    Rectangle {
        x: root.slim ? 12 : 16; y: root.low ? (root.height - height) / 2 : root.side === 44 ? 16 : 12; width: root.side; height: root.side
        radius: root.side * 0.32
        color: root.on ? Look.primary : Look.high
        Symbol { anchors.centerIn: parent; icon: root.what.icon; filled: root.on; color: root.on ? Look.primaryInk : Look.soft; visible: !image.visible }
        Photo { id: image; anchors.fill: parent; file: root.what.image ?? ""; around: root.color; opacity: root.on ? 1 : 0.5 }
    }
    Symbol {
        anchors { right: parent.right; rightMargin: root.slim ? 12 : 16 }
        id: mark
        visible: !root.what.stuck && !root.what.busy  // nothing to choose
        y: root.low ? (root.height - height) / 2 : 18
        icon: root.on ? "check_circle" : "circle"
        filled: root.on
        color: root.on ? Look.primary : Look.line
    }
    Column {
        x: root.slim ? 58 : root.low ? 74 : 16
        y: root.low ? (root.height - height) / 2 : root.height - height - (root.side === 44 ? 14 : 12)
        width: (root.low ? (info.visible ? info.x : mark.x - 8) : root.width - 16) - x
        spacing: 1
        opacity: root.on ? 1 : 0.65
        Words { width: parent.width; text: root.what.text; weight: 600; color: root.on ? Look.tintInk : Look.text; elide: Text.ElideRight; wrapMode: Text.NoWrap }
        Words { width: parent.width; text: root.on || root.what.stuck ? root.what.value : Look.without(root.what.key); font.pixelSize: 13; color: Look.soft; elide: Text.ElideRight; wrapMode: Text.NoWrap }
    }
    Ring { visible: !!root.what.busy; anchors.centerIn: mark; width: 24; line: 3; swing: 0 }
    Tap { id: tap; visible: !root.what.busy; label: root.what.text + ": " + root.what.value; Accessible.role: Accessible.CheckBox; Accessible.checked: root.on; onPressedOn: root.toggled(!root.on) }
    Item {
        id: info
        visible: !!root.what.more && !root.what.busy
        width: root.slim ? 28 : 36; height: width
        anchors { right: mark.left; rightMargin: root.what.stuck ? -30 : root.slim ? 0 : 2; verticalCenter: mark.verticalCenter }
        Symbol { anchors.centerIn: parent; icon: "info"; color: root.on ? Look.tintInk : Look.soft; font.pixelSize: 22 }
        Tap { radius: 18; label: root.what.more ?? ""; onPressedOn: root.more() }
    }
}
