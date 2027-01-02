import QtQuick
import QtQuick.Shapes

// A key, and a finger that keeps tapping it. With more than one key they take turns.
Item {
    id: root
    property var keys: []
    property bool running: true
    readonly property int cycle: 2400  // three taps and a pause
    property real time: 0
    readonly property string key: keys[Math.floor(time) % Math.max(1, keys.length)] ?? ""
    readonly property real now: (time % 1) * cycle
    // 0 is up, 1 is down: quickly down, and a little slower up.
    function bump(at) { const t = now - at; return t < 0 ? Math.max(0, 1 + t / 130) : Math.max(0, 1 - t / 210) }
    readonly property real down: { const d = Math.max(bump(300), bump(750), bump(1200)); return d * d * (3 - 2 * d) }
    // The ring that spreads from the last tap.
    readonly property real since: now >= 1200 ? now - 1200 : now >= 750 ? now - 750 : now >= 300 ? now - 300 : 9999
    readonly property real spread: Math.min(1, since / 420)
    NumberAnimation on time { from: 0; to: Math.max(1, root.keys.length); duration: root.cycle * Math.max(1, root.keys.length); loops: Animation.Infinite; running: root.running && root.visible }

    width: 104; height: 92
    Accessible.role: Accessible.StaticText
    Accessible.name: keys.join(", ")

    Rectangle { y: 7; width: 84; height: 70; radius: 18; color: Look.dark ? Qt.darker(Look.primary, 2.2) : Qt.darker(Look.tint, 1.35) }  // the side of the key
    Rectangle {
        id: cap
        y: 6 * root.down; width: 84; height: 70; radius: 18
        color: Qt.tint(Look.tint, Qt.alpha(Look.primary, 0.4 * root.down))
        Words { x: 13; y: 8; text: root.key; weight: 750; font.pixelSize: 24; wrapMode: Text.NoWrap; color: Look.tintInk }
    }
    Rectangle {
        readonly property real size: 14 + 46 * root.spread
        x: 57 - size / 2; y: 44 - size / 2; width: size; height: size; radius: size / 2
        color: "transparent"; border.width: 3; border.color: Look.primary
        opacity: root.spread < 1 ? 1 - root.spread : 0
    }
    // The end of an index finger, as a drawing in lines. It comes from below; who shows it cuts it off there.
    Shape {
        x: 57 + 4 * (1 - root.down); y: 41 + 11 * (1 - root.down)
        rotation: -20; transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeWidth: 3; strokeColor: Look.text; fillColor: Look.surface
            capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
            PathSvg { path: "M-16 104C-15 84 -14 66 -14 50C-14 38 -13 26 -13 15C-13 5 -8 0 0 0C8 0 13 5 13 15C13 26 14 38 14 50C14 66 15 84 16 104" }
        }
        ShapePath {
            strokeWidth: 2.2; strokeColor: Look.text; fillColor: "transparent"
            capStyle: ShapePath.RoundCap; joinStyle: ShapePath.RoundJoin
            PathSvg { path: "M-7.5 19V12C-7.5 7 -4.5 5 0 5C4.5 5 7.5 7 7.5 12V19C5 22 -5 22 -7.5 19ZM-7 42Q0 45.5 7 42M-5 47.5Q0 50 5 47.5" }
        }
    }
}
