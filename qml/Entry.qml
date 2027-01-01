import QtQuick

// A line to type in.
Rectangle {
    id: root
    property alias text: input.text
    property alias hint: hint.text
    property bool secret: false
    property alias shown: eye.shown
    property bool wrong: false
    property string label
    signal edited(string text)
    signal accepted()

    implicitWidth: 260
    implicitHeight: 46
    radius: 14
    color: Look.high
    border.width: input.activeFocus || wrong ? 2 : 0
    border.color: wrong ? Look.error : Look.primary

    function focusNow() { input.forceActiveFocus() }

    TextInput {
        id: input
        anchors { fill: parent; leftMargin: 16; rightMargin: root.secret ? 48 : 16 }
        verticalAlignment: TextInput.AlignVCenter
        clip: true
        color: Look.text
        selectionColor: Look.primary
        selectedTextColor: Look.primaryInk
        selectByMouse: true
        font.family: Look.font
        font.pixelSize: 15
        echoMode: root.secret && !eye.shown ? TextInput.Password : TextInput.Normal
        passwordCharacter: "•"
        activeFocusOnTab: true
        onTextEdited: root.edited(text)
        onAccepted: root.accepted()
        Accessible.role: Accessible.EditableText
        Accessible.name: root.label || hint.text
        Accessible.passwordEdit: root.secret
        Words { id: hint; anchors.verticalCenter: parent.verticalCenter; width: parent.width; elide: Text.ElideRight; wrapMode: Text.NoWrap; color: Look.soft; opacity: 0.8; visible: !input.text }
    }
    Symbol {
        id: eye
        property bool shown: false
        visible: root.secret
        anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
        icon: shown ? "visibility_off" : "visibility"
        font.pixelSize: 22
        MouseArea { anchors { fill: parent; margins: -8 } cursorShape: Qt.PointingHandCursor; onClicked: eye.shown = !eye.shown }
    }
}
