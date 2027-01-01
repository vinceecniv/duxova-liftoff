import QtQuick
import QtQuick.Controls.Basic as C

// One of a long list, with a field to search. options: [{ value, text }]
Rectangle {
    id: root
    property var options: []
    property var value
    property string label
    property string empty: "–"
    readonly property var current: options.find(o => o.value === value)
    signal chosen(var value)

    implicitWidth: 260
    implicitHeight: 46
    radius: 14
    color: Look.high

    Words { anchors { left: parent.left; leftMargin: 16; right: arrow.left; rightMargin: 6; verticalCenter: parent.verticalCenter } text: root.current ? root.current.text : root.value || root.empty; elide: Text.ElideRight; wrapMode: Text.NoWrap }
    Symbol { id: arrow; anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter } icon: "expand_more" }
    Tap { label: root.label + ": " + (root.current ? root.current.text : ""); onPressedOn: popup.open() }

    C.Popup {
        id: popup
        y: root.height + 4
        width: Math.max(root.width, 260)
        height: Math.min(360, list.contentHeight + (search.visible ? 66 : 16))
        padding: 8
        modal: true
        dim: false
        margins: 12
        background: Rectangle { radius: 18; color: Look.raised; border.color: Look.line }
        enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Look.quick } }
        onOpened: { search.text = ""; search.focusNow(); list.positionViewAtIndex(Math.max(0, list.model.findIndex(o => o.value === root.value)), ListView.Center) }
        contentItem: Item {
            Entry { id: search; width: parent.width; visible: root.options.length > 10; label: root.label; hint: T.t("search"); onAccepted: if (list.count) { root.chosen(list.model[0].value); popup.close() } }
            ListView {
                id: list
                anchors { fill: parent; topMargin: search.visible ? 52 : 0 }
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: search.text ? root.options.filter(o => o.text.toLowerCase().includes(search.text.toLowerCase())) : root.options
                C.ScrollBar.vertical: C.ScrollBar { }
                delegate: Rectangle {
                    id: line
                    required property var modelData
                    width: list.width
                    height: 42
                    radius: 12
                    color: modelData.value === root.value ? Look.tint : "transparent"
                    Words { anchors { left: parent.left; right: parent.right; margins: 12; verticalCenter: parent.verticalCenter } text: line.modelData.text; elide: Text.ElideRight; wrapMode: Text.NoWrap }
                    Tap { label: line.modelData.text; onPressedOn: { root.chosen(line.modelData.value); popup.close() } }
                }
            }
        }
    }
}
