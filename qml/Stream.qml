import QtQuick
import QtQuick.Shapes

// What happens to the drive: data goes from Duxova into it and it fills up. Then it is read back, under a magnifying glass.
Item {
    id: root
    property bool checking: false
    property bool file: false  // an ISO instead of a drive
    property real part: 0
    property real written: checking ? 1 : Math.max(0, Math.min(1, part))
    property real checked: checking ? Math.max(0, Math.min(1, part)) : 0
    property real time: 0  // from 0 to 1, over and over
    property real tide: 0  // the same, slower: for the waves
    readonly property bool over: checking && checked > 0.995
    readonly property color pink: Look.dark ? "#ffb1c8" : "#e57f9f"
    width: 400; height: 136
    Behavior on written { NumberAnimation { duration: 400; easing.type: Easing.OutCubic } }
    Behavior on checked { NumberAnimation { duration: 400; easing.type: Easing.OutCubic } }
    NumberAnimation on time { from: 0; to: 1; duration: 2600; loops: Animation.Infinite; running: root.visible }
    NumberAnimation on tide { from: 0; to: 1; duration: 13000; loops: Animation.Infinite; running: root.visible }

    Shape {
        x: -80; y: root.height / 2 - 128; width: 256; height: 256; scale: 0.48
        preferredRendererType: Shape.CurveRenderer
        ShapePath { strokeWidth: -1; fillColor: Look.primary; fillRule: ShapePath.OddEvenFill; PathSvg { path: "M68 28H126C182 28 228 72 228 128S182 228 126 228H68A40 40 0 0 1 28 188V68A40 40 0 0 1 68 28Z" + Look.star } }
    }

    // ------------------------------------------------ the data
    Repeater {
        model: 14
        Rectangle {
            required property int index
            readonly property real way: (root.time + index / 14) % 1
            readonly property real at: root.checking ? 1 - way : way
            readonly property real lane: [-1, 5, -5, 2, -3, 6, 0, -6, 3, -2, 4.5, -4, 1, -5.5][index] * 6
            readonly property real from: 102
            readonly property real to: plug.visible ? plug.x - 2 : body.x - 4
            width: 7 + (index * 3) % 4 * 1.6; height: width; radius: index % 3 ? 2.5 : width / 2
            color: index % 4 === 1 ? root.pink : Look.primary
            // Wide in the middle, and together where it goes in.
            x: from + (to - from) * at - width / 2
            y: root.height / 2 + lane * (0.45 + 0.55 * Math.sin(Math.PI * at)) - height / 2
            opacity: Math.min(1, way * 7, (1 - way) * 7) * (index % 2 ? 1 : 0.65) * (root.over || !root.checking && root.written > 0.995 ? 0 : 1)
        }
    }

    // ------------------------------------------------ the drive
    Rectangle {
        id: plug
        visible: !root.file
        anchors { right: body.left; rightMargin: -2; verticalCenter: body.verticalCenter }
        width: 34; height: 52; radius: 7; color: Look.dark ? "#a493d0" : "#a592cf"
        Repeater { model: 2; Rectangle { required property int index; x: 9; y: index ? 31 : 11; width: 10; height: 10; radius: 2.5; color: Look.hero } }
    }
    Rectangle {
        id: body
        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
        width: root.file ? 128 : 164; height: root.file ? 136 : 96; radius: 26
        color: Look.dark ? "#6a53a6" : "#cdbcec"
        // Three waves through each other, each with its own length, speed and direction. All come around with the tide.
        function wave(y: real): real {
            const t = root.tide * 2 * Math.PI
            return (0.5 * Math.sin(y / 10 + 9 * t) + 0.3 * Math.sin(y / 5.5 - 7 * t + 1) + 0.4 * Math.sin(y / 21 + 4 * t + 2)) * (0.8 + 0.3 * Math.sin(3 * t))
        }
        // From the left to a waving edge, inside the round corners: row by row, because there are no masks.
        function fill(part: real, swing: real): string {
            const w = width - 12, h = height - 12, r = radius - 6, left = [], right = []
            if (part <= 0) return "M0 0"
            const edge = part > 0.995 ? w : 8 + part * (w - 8)
            // Calm at both ends, so there is always something between the side and the edge.
            const high = swing * Math.min(1, edge / 32, (w - edge) / 24)
            const row = y => {
                const d = Math.max(r - y, y - (h - r), 0), cut = r - Math.sqrt(Math.max(0, r * r - d * d))
                return [cut, Math.min(w - cut, edge + high * wave(y))]
            }
            // One piece, as far from the middle as it has a width. A shape without one is drawn as a loose line.
            let top = h / 2, bottom = h / 2
            while (top > 0) { const [from, to] = row(top - 1); if (to - from < 0.7) break; top-- }
            while (bottom < h) { const [from, to] = row(bottom + 1); if (to - from < 0.7) break; bottom++ }
            for (let y = top; ; y = Math.min(bottom, y + 2)) {
                const [from, to] = row(y)
                left.push((from + 6).toFixed(1) + " " + (y + 6)); right.push((to + 6).toFixed(1) + " " + (y + 6))
                if (y >= bottom) break
            }
            return "M" + left.join("L") + "L" + right.reverse().join("L") + "Z"
        }
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath { strokeWidth: -1; fillColor: Look.primary; PathSvg { path: body.fill(root.written, 7) } }
            ShapePath { strokeWidth: -1; fillColor: Look.dark ? "#f6edff" : "#3b2376"; PathSvg { path: body.fill(root.checked, 5) } }
        }
        // What is on it, twice: in the ink for the empty part, and in that for the full part as far as it is filled.
        component Mark: Item {
            property color ink
            width: body.width; height: body.height
            Symbol { visible: !root.file; anchors { right: parent.right; rightMargin: 20; verticalCenter: parent.verticalCenter } icon: "usb"; font.pixelSize: 34; color: parent.ink }
            Words { visible: root.file; anchors.centerIn: parent; text: "ISO"; weight: 750; font.pixelSize: 32; color: parent.ink }
        }
        Mark { ink: Look.primary; visible: !root.over }
        Item { clip: true; visible: !root.over; width: 14 + (body.width - 20) * root.written; height: parent.height; Mark { ink: Look.primaryInk } }
        Symbol {
            anchors.centerIn: parent
            icon: "check"; font.pixelSize: 64; font.weight: 700
            color: Look.dark ? "#381e72" : "#ffffff"
            scale: root.over ? 1 : 0.4; opacity: root.over ? 1 : 0
            Behavior on scale { NumberAnimation { duration: Look.calm; easing.type: Easing.OutBack } }
            Behavior on opacity { NumberAnimation { duration: Look.quick } }
        }
    }

    // ------------------------------------------------ the magnifying glass, at the place that is read
    Item {
        id: glass
        readonly property real size: 68
        x: body.x + 6 + (body.width - 12) * root.checked - size / 2
        y: body.y + body.height / 2 - size / 2 + 9 * Math.sin(root.time * 2 * Math.PI)
        width: size; height: size
        opacity: root.checking && !root.over ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Look.calm } }
        // The edge around it keeps it apart from the drive in every color.
        Rectangle { x: glass.size * 0.8 - 3; y: glass.size * 0.8 - 9.5; width: 46; height: 19; radius: 9.5; color: Look.hero; transformOrigin: Item.Left; rotation: 45 }
        Rectangle { anchors { fill: parent; margins: -3 } radius: width / 2; color: "transparent"; border.width: 4; border.color: Look.hero }
        Rectangle { x: glass.size * 0.8; y: glass.size * 0.8 - 6.5; width: 40; height: 13; radius: 6.5; color: root.pink; transformOrigin: Item.Left; rotation: 45 }
        Rectangle { anchors.fill: parent; radius: width / 2; color: "#40ffffff"; border.width: 7; border.color: root.pink }
        Rectangle { x: 18; y: 17; width: 17; height: 7; radius: 3.5; rotation: -40; color: "#ccffffff" }
    }
}
