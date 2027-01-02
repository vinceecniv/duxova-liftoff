import QtQuick
import QtQuick.Shapes

// A press that spreads from where it was, as in Material 3. A gradient in the shape of the button: no mask, so it
// works without a graphics card.
Shape {
    id: root
    property color ink
    property real radius
    property point from
    property bool held  // it stays while somebody holds the button
    signal over()

    readonly property real most: 1.35 * Math.hypot(Math.max(from.x, width - from.x), Math.max(from.y, height - from.y))  // the soft edge is past the corners then
    property real spread: 0
    readonly property color full: Qt.alpha(ink, 0.12)
    preferredRendererType: Shape.CurveRenderer
    ShapePath {
        strokeWidth: -1
        fillGradient: RadialGradient {
            centerX: root.from.x; centerY: root.from.y; focalX: centerX; focalY: centerY
            centerRadius: Math.max(1, root.most * (0.15 + 0.85 * root.spread))
            GradientStop { position: 0; color: root.full }
            GradientStop { position: 0.7; color: root.full }
            GradientStop { position: 1; color: Qt.alpha(root.ink, 0) }
        }
        PathRectangle { width: root.width; height: root.height; radius: Math.min(root.radius, root.width / 2, root.height / 2) }
    }
    NumberAnimation on spread { from: 0; to: 1; duration: 450; easing.type: Easing.OutQuad }
    // A quick click shows most of it too.
    Timer { id: least; interval: 225; running: true }
    NumberAnimation on opacity { id: fade; running: !root.held && !least.running; from: 1; to: 0; duration: 375; onFinished: root.over() }
}
