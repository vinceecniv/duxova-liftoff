import QtQuick

Item {
    id: root
    property string file
    property color around: Look.card
    visible: image.status === Image.Ready
    Image { id: image; anchors.fill: parent; source: root.file ? L.address(root.file) : ""; sourceSize: Qt.size(root.width * 3, 0); fillMode: Image.PreserveAspectCrop; asynchronous: true; clip: true }
    Corners { anchors.fill: parent; around: root.around }
}
