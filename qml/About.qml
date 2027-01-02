import QtQuick
import QtQuick.Controls.Basic as C

// What this app is, where it lives, and whose work is in it. A licence opens in the same window, so it also reads without internet.
C.Popup {
    id: root
    property var reading: null  // the licence that is open
    readonly property var parts: [
        { name: L.name, license: "MIT", more: "license_app", files: ["LICENSE"] },
        { name: "Raspberry Pi Imager", license: "Apache 2.0", more: "license_engine", files: ["LICENSES/rpi-imager-Apache-2.0.txt"] },
        { name: "Qt", license: "LGPL 3", more: "license_qt", files: ["LICENSES/Qt-LGPL-3.0.txt", "LICENSES/Qt-GPL-3.0.txt"] },
        { name: "Google Sans Flex, Fira Code, Material Symbols", license: "OFL 1.1, Apache 2.0", more: "license_fonts", files: ["LICENSES/GoogleSansFlex-OFL.txt", "LICENSES/FiraCode-OFL.txt", "LICENSES/MaterialSymbols-Apache-2.0.txt"] }]
    function read(part) { reading = part; text.contentY = 0; back.forceActiveFocus() }

    parent: C.Overlay.overlay
    x: parent ? Math.round((parent.width - width) / 2) : 0; y: parent ? Math.round((parent.height - height) / 2) : 0  // centerIn keeps a high one at the top
    width: 620
    scale: parent ? Math.min(1, (parent.height - 24) / height) : 1  // long languages in a low window
    padding: 32
    modal: true
    focus: true
    C.Overlay.modal: Rectangle { color: "#99000000" }
    background: Rectangle { radius: 32; color: Look.raised }
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: Look.quick } }
    onAboutToShow: reading = null
    onOpened: if (!reading) close.forceActiveFocus()

    contentItem: Item {
        implicitHeight: about.height
        Column {
            id: about
            width: parent.width; spacing: 20
            visible: !root.reading
            Row {
                width: parent.width; spacing: 18
                Image { id: logo; source: Look.dark ? "qrc:/assets/logo-dark.svg" : "qrc:/assets/logo-light.svg"; sourceSize: Qt.size(64, 64) }
                Column {
                    anchors.verticalCenter: logo.verticalCenter; spacing: 2
                    Words { text: L.name; weight: 650; font.pixelSize: 26 }
                    Words { text: T.t("version", L.version); color: Look.soft; font.pixelSize: 14 }
                }
            }
            Column {
                width: parent.width; spacing: 8
                Words { width: parent.width; text: T.t("about_more") }
                Words { width: parent.width; text: T.t(L.counts ? "about_private_count" : "about_private"); color: Look.soft; font.pixelSize: 14 }
            }
            Flow {
                width: parent.width; spacing: 8
                Action { icon: "language"; kind: "tint"; text: "duxova.com/liftoff"; onClicked: Qt.openUrlExternally("https://duxova.com/liftoff") }
                Action { icon: "code"; kind: "card"; text: T.t("about_source"); onClicked: Qt.openUrlExternally("https://github.com/vinceecniv/duxova-liftoff") }
                Action { icon: "bug_report"; kind: "card"; text: T.t("about_report"); onClicked: Qt.openUrlExternally("https://github.com/vinceecniv/duxova-liftoff/issues") }
            }
            Column {
                width: parent.width; spacing: 4
                Words { text: T.t("licenses"); weight: 600; font.pixelSize: 16; bottomPadding: 6 }
                Repeater {
                    model: root.parts
                    Rectangle {
                        id: part
                        required property var modelData
                        required property int index
                        readonly property bool first: index === 0
                        readonly property bool last: index === root.parts.length - 1
                        width: parent.width; height: lines.height + 20
                        topLeftRadius: first ? 18 : 6; topRightRadius: topLeftRadius
                        bottomLeftRadius: last ? 18 : 6; bottomRightRadius: bottomLeftRadius
                        color: Look.high
                        Column {
                            id: lines
                            anchors { left: parent.left; leftMargin: 18; right: kind.left; rightMargin: 12; verticalCenter: parent.verticalCenter }
                            spacing: 1
                            Words { width: parent.width; text: part.modelData.name; weight: 600; font.pixelSize: 14 }
                            Words { width: parent.width; text: T.t(part.modelData.more); color: Look.soft; font.pixelSize: 13 }
                        }
                        Words { id: kind; anchors { right: arrow.left; rightMargin: 6; verticalCenter: parent.verticalCenter } text: part.modelData.license; color: Look.soft; font.pixelSize: 13; wrapMode: Text.NoWrap }
                        Symbol { id: arrow; anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter } icon: "chevron_right"; font.pixelSize: 20 }
                        Tap { radius: 12; label: part.modelData.name + ", " + part.modelData.license; onPressedOn: root.read(part.modelData) }
                    }
                }
            }
            Item {
                width: parent.width; height: close.height
                Words { anchors { left: parent.left; right: close.left; rightMargin: 12; verticalCenter: parent.verticalCenter } text: "© 2026 vinceecniv"; color: Look.soft; font.pixelSize: 13 }
                Action { id: close; anchors.right: parent.right; text: T.t("close"); onClicked: root.close() }
            }
        }
        // As high as what it replaces, so the window stays where it is.
        Item {
            anchors.fill: parent
            visible: !!root.reading
            Words { id: title; width: parent.width; text: root.reading?.name ?? ""; weight: 650; font.pixelSize: 22 }
            Flickable {
                id: text
                anchors { left: parent.left; right: parent.right; top: title.bottom; topMargin: 14; bottom: foot.top; bottomMargin: 16 }
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                contentHeight: words.height
                C.ScrollBar.vertical: C.ScrollBar { }
                Words { id: words; width: parent.width - 16; text: root.reading ? L.license(root.reading.files) : ""; color: Look.soft; font.pixelSize: 13 }
            }
            Row {
                id: foot
                anchors { right: parent.right; bottom: parent.bottom }
                spacing: 8
                Action { id: back; kind: "plain"; text: T.t("back"); onClicked: { root.reading = null; close.forceActiveFocus() } }
                Action { text: T.t("close"); onClicked: root.close() }
            }
        }
    }
}
