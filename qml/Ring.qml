import QtQuick
import QtQuick.Shapes

// How far it is, as a line that waves around a circle, like the one of Dux. It turns while that is not known yet.
Item {
    id: root
    property real part: -1           // from 0 to 1, below 0 when it is not known
    property color color: Look.primary
    property color rest: Look.high
    property real line: 10
    property int waves: 12
    property real swing: line * 0.55  // how far the wave goes to either side
    property real shown: Math.max(0, Math.min(1, part))
    property real phase: 0
    height: width
    readonly property bool known: part >= 0
    readonly property real radius: width / 2 - line / 2 - swing
    readonly property real gap: radius > 0 ? line * 2 / radius : 0  // between the two ends, in radians
    readonly property real end: known ? 2 * Math.PI * shown : Math.PI / 2
    readonly property bool whole: known && shown > 0.995

    Behavior on shown { NumberAnimation { duration: 400; easing.type: Easing.OutCubic } }
    NumberAnimation on phase { from: 0; to: 2 * Math.PI; duration: 1600; loops: Animation.Infinite; running: root.visible }
    RotationAnimator { target: drawing; from: 0; to: 360; duration: 1800; loops: Animation.Infinite; running: root.visible && !root.known; onStopped: drawing.rotation = 0 }

    // From the top, clockwise; a wave is made of short straight pieces.
    function arc(from: real, to: real, high: real): string {
        const n = Math.max(1, Math.ceil((to - from) / (2 * Math.PI) * waves * (high ? 14 : 8))), c = width / 2
        let d = ""
        for (let i = 0; i <= n; i++) {
            const a = from + (to - from) * i / n, l = radius + high * Math.sin(waves * a - phase)
            d += (i ? "L" : "M") + (c + l * Math.sin(a)).toFixed(2) + " " + (c - l * Math.cos(a)).toFixed(2)
        }
        return d
    }

    Shape {
        id: drawing
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeWidth: root.line * 0.6; strokeColor: root.end + 2 * root.gap < 2 * Math.PI ? root.rest : "transparent"
            fillColor: "transparent"; capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
            PathSvg { path: root.radius > 0 && root.end + 2 * root.gap < 2 * Math.PI ? root.arc(root.end + root.gap, 2 * Math.PI - root.gap, 0) : "M0 0" }
        }
        ShapePath {
            strokeWidth: root.line; strokeColor: root.color
            fillColor: "transparent"; capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
            PathSvg { path: root.radius > 0 ? root.arc(0, Math.max(0.001, root.end), root.whole ? 0 : root.swing) : "M0 0" }
        }
    }
}
