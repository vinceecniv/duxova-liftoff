import QtQuick
import QtQuick.Shapes

// A line that waves from left to right for as long as something is being looked for. The straight sister of Ring.
Item {
    id: root
    property bool on: true
    property real line: 3
    property real time: 0  // from 0 to 1, over and over
    height: 12
    opacity: on ? 1 : 0
    visible: opacity > 0
    Behavior on opacity { NumberAnimation { duration: Look.calm } }
    NumberAnimation on time { from: 0; to: 1; duration: 1700; loops: Animation.Infinite; running: root.visible }

    // The front leaves quickly and the back follows.
    readonly property real front: Math.min(1, ease(time / 0.75))
    readonly property real back: Math.max(0, ease((time - 0.3) / 0.7))
    function ease(t: real): real { const x = Math.max(0, Math.min(1, t)); return x * x * (3 - 2 * x) }
    function wave(from: real, to: real): string {
        const middle = height / 2, room = width - line
        let d = ""
        for (let x = from * room, end = Math.max(from * room + 0.1, to * room); ; x = Math.min(end, x + 4)) {
            d += (d ? "L" : "M") + (x + line / 2).toFixed(1) + " " + (middle + 3 * Math.sin(x / 7 - time * 6 * Math.PI)).toFixed(2)
            if (x >= end) return d
        }
    }
    Rectangle { anchors.verticalCenter: parent.verticalCenter; width: parent.width; height: root.line; radius: height / 2; color: Look.high; opacity: 0.6 }
    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeWidth: root.line; strokeColor: Look.primary; fillColor: "transparent"; capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
            PathSvg { path: root.width > 20 ? root.wave(root.back, root.front) : "M0 0" }
        }
    }
}
