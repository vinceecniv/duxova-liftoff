import QtQuick
import QtQuick.Shapes

// The mark of Liftoff: the D of Duxova as a rocket in flight.
Item {
    id: root
    property color body: Look.primary
    property color window: Look.surface
    property color flame: Look.dark ? "#ffb1c8" : "#e57f9f"
    property bool single: false  // in one color, as the icon of a button: the star is a hole
    readonly property real unit: width / 176  // of the icon, without the room around it
    height: width

    Item {
        // The middle of the D
        x: 112 * root.unit; y: 64 * root.unit
        rotation: -45
        Shape {
            x: -128; y: -128; width: 256; height: 256; scale: 0.64 * root.unit
            preferredRendererType: Shape.CurveRenderer
            ShapePath { strokeWidth: -1; fillColor: root.body; fillRule: ShapePath.OddEvenFill; PathSvg { path: "M68 28H126C182 28 228 72 228 128S182 228 126 228H68A40 40 0 0 1 28 188V68A40 40 0 0 1 68 28Z" + (root.single ? Look.star : "") } }
        }
        Shape {
            visible: !root.single
            x: -128; y: -128; width: 256; height: 256; scale: 0.64 * root.unit
            preferredRendererType: Shape.CurveRenderer
            ShapePath { strokeWidth: -1; fillColor: root.window; PathSvg { path: Look.star } }
        }
        Repeater {
            model: [[-38, 28], [0, 58], [38, 28]]
            Rectangle {
                required property var modelData
                required property int index
                property real burn: 1
                width: modelData[1] * burn * root.unit; height: 19 * root.unit; radius: height / 2
                x: -78 * root.unit - width; y: modelData[0] * root.unit - height / 2
                color: root.single ? root.body : index === 1 ? root.flame : Qt.alpha(root.body, 0.6)
                SequentialAnimation on burn {
                    loops: Animation.Infinite; running: root.visible && root.Window.active && !root.single
                    NumberAnimation { to: 0.78; duration: 900 + index * 140; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 1; duration: 900 + index * 140; easing.type: Easing.InOutSine }
                }
            }
        }
    }
}
