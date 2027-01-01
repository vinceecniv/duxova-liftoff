import QtQuick
import QtQuick.Shapes

// A round shape with soft waves, as Duxova uses them.
Shape {
    id: root
    property color color: Look.tint
    property int waves: 9
    property real depth: 0.07
    height: width
    preferredRendererType: Shape.CurveRenderer
    ShapePath {
        strokeWidth: -1
        fillColor: root.color
        PathSvg {
            path: {
                const r = root.width / 2, n = root.waves * 16; let d = ""
                for (let i = 0; i < n; i++) {
                    const a = 2 * Math.PI * i / n, l = r * (1 - root.depth + root.depth * Math.cos(root.waves * a))
                    d += (i ? "L" : "M") + (r + l * Math.cos(a)).toFixed(2) + " " + (r + l * Math.sin(a)).toFixed(2)
                }
                return r > 0 ? d + "Z" : "M0 0Z"
            }
        }
    }
}
