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
        width: 56; height: 54; radius: 6; color: Look.dark ? "#a493d0" : "#a592cf"
        Repeater { model: 2; Rectangle { required property int index; x: 20; y: index ? 32 : 11; width: 12; height: 11; radius: 2.5; color: Look.hero } }
    }
    Rectangle {
        id: body
        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
        width: root.file ? 128 : 154; height: root.file ? 136 : 96; radius: 26
        color: Look.dark ? "#6a53a6" : "#cdbcec"
        // Paler while it is checked, so that what has been checked stands out.
        property color ink: !root.checking ? Look.primary : Look.dark ? "#9a82cf" : "#9c87cf"
        Behavior on ink { ColorAnimation { duration: 2 * Look.calm } }
        readonly property real level: root.written > 0.995 ? height - 12 : 7 + root.written * (height - 19)  // how high it stands
        // Three waves through each other, each with its own length, speed and direction. All come around with the tide.
        function wave(x: real): real {
            const t = root.tide * 2 * Math.PI
            return (0.5 * Math.sin(x / 15 + 9 * t) + 0.3 * Math.sin(x / 8 - 7 * t + 1) + 0.4 * Math.sin(x / 32 + 4 * t + 2)) * (0.8 + 0.3 * Math.sin(3 * t))
        }
        // Inside the round corners, column by column, because there are no masks: everything below a height, from the left to a place.
        function inside(to: real, height_: var): string {
            const w = width - 12, h = height - 12, r = radius - 6, above = [], below = []
            const column = x => {
                const d = Math.max(r - x, x - (w - r), 0), cut = r - Math.sqrt(Math.max(0, r * r - d * d))
                return [Math.max(cut, h - height_(x)), h - cut]
            }
            // One piece, as far from its middle as it has a height. A shape without one is drawn as a loose line.
            let left = to / 2, right = to / 2
            while (left > 0) { const x = Math.max(0, left - 1), [a, b] = column(x); if (b - a < 0.7) break; left = x }
            while (right < to) { const x = Math.min(to, right + 1), [a, b] = column(x); if (b - a < 0.7) break; right = x }
            for (let x = left; ; x = Math.min(right, x + (x < r || x > w - r - 2 ? 1 : 3))) {
                const [a, b] = column(x)
                above.push((x + 6).toFixed(1) + " " + (a + 6).toFixed(1)); below.push((x + 6).toFixed(1) + " " + (b + 6).toFixed(1))
                if (x >= right) break
            }
            return above.length > 1 ? "M" + above.join("L") + "L" + below.reverse().join("L") + "Z" : "M0 0"
        }
        // Data is poured in, and stands level. Calm at the bottom and the top.
        function poured(): string {
            if (root.written <= 0) return "M0 0"
            const high = 6 * Math.min(1, level / 26, (height - 12 - level) / 14)
            return inside(width - 12, x => level + high * wave(x))
        }
        // It is read as a line of text: a straight edge, in the middle of the glass.
        function read(): string { return root.checked > 0.002 ? inside((width - 12) * root.checked, () => height) : "M0 0" }
        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            ShapePath { strokeWidth: -1; fillColor: body.ink; PathSvg { path: body.poured() } }
            ShapePath { strokeWidth: -1; fillColor: Look.dark ? "#f6edff" : "#3b2376"; PathSvg { path: body.read() } }
        }
        // What is on it, twice: in the ink for the empty part, and in that for the full part as far as it is filled.
        component Mark: Item {
            property color ink
            width: body.width; height: body.height
            Symbol { visible: !root.file; anchors { right: parent.right; rightMargin: 20; verticalCenter: parent.verticalCenter } icon: "usb"; font.pixelSize: 34; color: parent.ink }
            Words { visible: root.file; anchors.centerIn: parent; text: "ISO"; weight: 750; font.pixelSize: 32; color: parent.ink }
        }
        Mark { ink: Look.primary; visible: !root.over }
        Item { id: full; clip: true; visible: !root.over; y: 6 + body.height - 12 - body.level; width: parent.width; height: parent.height - y; Mark { y: -full.y; ink: Look.primaryInk } }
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
