import QtQuick
import QtQuick.Shapes

// The liftoff: a rocket that rises out of the clouds, with confetti for who made it. Everything follows from the time.
Item {
    id: root
    property real middle: width / 2     // where the rocket goes up
    property real size: 150
    property bool rocket: true
    property real low: 0                // the bottom of what is in front of the scene
    readonly property real time: clock.elapsedTime
    readonly property real risen: { const p = Math.min(1, Math.max(0, time - 0.3) / 7); return 1 - Math.pow(1 - p, 3) }
    readonly property real ground: height - 78
    readonly property real nose: ground - size * 0.9 - risen * (ground - size * 0.9 - height * 0.16)  // the top of the rocket
    readonly property var confetti: {
        const out = [], colors = [Look.primary, ship.flame, Look.dark ? "#efb8c8" : "#7d5260", Look.dark ? "#a8c7fa" : "#4a7bd0", Look.dark ? "#f6d77a" : "#e0a526"]
        for (let i = 0; i < 44; i++) {
            const side = i % 2 ? 1 : -1, r = n => { const v = Math.sin(i * 127.1 + n * 311.7) * 43758.5; return v - Math.floor(v) }
            out.push({ side: side, vx: -side * (90 + 420 * r(1)), vy: -(520 + 420 * r(2)), turn: 200 + 500 * r(3), wide: 7 + 7 * r(4), long: 7 + 11 * r(5), late: r(6) * 0.5, color: colors[i % colors.length] })
        }
        return out
    }
    clip: true
    onVisibleChanged: if (visible) clock.reset()
    FrameAnimation { id: clock; running: root.visible && (root.Window.active || elapsedTime < 120) }  // it flies on for who looks at it, and costs nothing for who does not

    component Cloud: Rectangle { property real r; width: 2 * r; height: 2 * r; radius: r }
    component Bank: Item {
        id: bank
        property color color
        property real low: 0        // how far it is below the ground
        property real way: 1
        property int seed: 0
        readonly property int count: Math.ceil(root.width / 90) + 2
        Rectangle { y: root.ground + bank.low + 44; width: root.width; height: root.height; color: bank.color }
        Repeater {
            model: bank.count
            Cloud {
                required property int index
                r: 62 + 34 * Math.sin(index * 2.4 + bank.seed)
                x: (index - 0.5) * 90 - r + bank.way * 12 * Math.sin(root.time * 0.35 + index + bank.seed)
                y: root.ground + bank.low - r * 0.6 + root.risen * 26 + 4 * Math.sin(root.time * 0.5 + index * 1.7)
                color: bank.color
            }
        }
    }

    // Stars that pass by: it keeps going up, also when the rocket stays in the picture. Near ones are larger and faster.
    Repeater {
        model: root.rocket ? 46 : 0
        Shape {
            id: star
            required property int index
            function some(n: int): real { const v = Math.sin(index * 91.7 + n * 269.5) * 43758.5; return v - Math.floor(v) }
            readonly property real near: Math.pow(some(1), 2.2)   // most are small
            readonly property real pace: 0.7 + 1.9 * some(2)
            readonly property real shift: 40 * some(3)
            readonly property real way: some(4) * (root.height + 60) + root.time * (12 + 30 * near + 26 * some(6))
            readonly property int round: Math.floor(way / (root.height + 60))
            // Two rhythms that never fit together, so no star repeats itself and no two do the same.
            readonly property real glow: { const s = 0.5 + 0.3 * Math.sin(root.time * pace + shift) + 0.2 * Math.sin(root.time * pace * 2.73 + shift * 1.9); return s * s }
            width: 20; height: 20
            x: some(7 + round) * root.width - 10;  // another place each time, so no group comes back
            y: way % (root.height + 60) - 40
            scale: (0.28 + 0.92 * near) * (0.75 + 0.35 * glow)
            rotation: 12 * Math.sin(root.time * 0.3 + shift)
            opacity: 0.12 + 0.78 * glow
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeWidth: -1; fillColor: Look.dark ? "#f3eaff" : Look.primary
                PathSvg { path: "M10 0Q11.3 8.7 20 10Q11.3 11.3 10 20Q8.7 11.3 0 10Q8.7 8.7 10 0Z" }
            }
        }
    }
    Bank { color: Look.dark ? "#6a53a6" : "#dccbfa"; low: -34; way: -1; seed: 3 }
    // The smoke under it
    Repeater {
        model: root.rocket ? 18 : 0
        Cloud {
            required property int index
            readonly property real life: (root.time / 2.6 + index / 18) % 1
            r: root.size * (0.06 + 0.24 * life)
            x: root.middle - r + (index % 2 ? 1 : -1) * root.size * 0.34 * life * (0.3 + index * 0.37 % 1) + ship.sway
            y: Math.min(root.ground, root.nose + root.size * 1.02 + life * root.size * 1.5) - r
            opacity: 0.85 * (1 - life) * Math.min(1, life * 8)
            color: Look.dark ? "#9a86cf" : "#ffffff"
        }
    }
    Rocket {
        id: ship
        visible: root.rocket
        readonly property real sway: (9 * Math.sin(root.time * 0.8) + 4 * Math.sin(root.time * 1.7)) * root.risen  // as if it floats on the wind
        width: root.size; rotation: -45 + 3.5 * Math.sin(root.time * 0.8 + 0.9) * root.risen; transformOrigin: Item.Center
        x: root.middle - width / 2 + sway; y: root.nose + 8 * Math.sin(root.time * 1.1) * root.risen + (root.risen < 1 ? Math.sin(root.time * 60) * (1 - root.risen) * 1.2 : 0)
        body: Look.primary; window: Look.hero
    }
    // Where it goes: it comes up between the two banks of clouds. In a low window it stays beside the card.
    Image {
        id: name
        readonly property real wide: Math.min(520, root.width * 0.5)
        readonly property bool free: root.low + 16 < root.ground + 1 - wide / 3.67
        readonly property real up: { const p = Math.min(1, Math.max(0, root.time - 1.2) / 2.6); return 1 - Math.pow(1 - p, 3) }
        visible: root.rocket && up > 0
        source: Look.dark ? "qrc:/assets/wordmark-dark.svg" : "qrc:/assets/wordmark-light.svg"
        width: free ? wide : Math.min(wide, root.middle * 2 - 72); height: width / 3.67
        sourceSize: Qt.size(1040, 1040 / 3.67)
        smooth: true; mipmap: true
        x: (free ? root.width / 2 : root.middle) - width / 2
        y: root.ground + 1 - height * up + 3 * Math.sin(root.time * 0.6) + (1 - up) * 40
    }
    Bank { color: Look.dark ? "#8570bd" : "#f6efff"; low: 6; seed: 0 }
    Repeater {
        model: root.time < 7 ? root.confetti : []
        Rectangle {
            required property var modelData
            readonly property real t: Math.max(0, root.time - 0.2 - modelData.late)
            readonly property real drag: (1 - Math.exp(-1.1 * t)) / 1.1  // paper slows down in the air
            width: modelData.wide; height: modelData.long; radius: modelData.wide > 11 ? width / 2 : 2
            x: (modelData.side > 0 ? root.width : 0) + modelData.vx * 1.5 * drag
            y: root.height * 0.72 + modelData.vy * 1.5 * drag + 75 * t * t
            rotation: modelData.turn * t
            visible: t > 0; opacity: Math.max(0, Math.min(1, (5.5 - t) / 1.5)); color: modelData.color
        }
    }
}
