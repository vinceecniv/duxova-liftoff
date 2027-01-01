import QtQuick

// Shapes that drift so slowly that you hardly see it. Only in the window that is in use.
Item {
    id: root
    property bool dark: Look.dark
    property color a: dark ? "#5d4599" : "#dfcdfd"
    property color b: dark ? "#5f4674" : "#f3cfe6"
    property color c: dark ? "#5a4a9c" : "#d4cdf9"
    property real time: 0
    clip: true

    function wave(times, start) { return Math.sin(2 * Math.PI * (time * times + start)) * 8 }
    Timer { interval: 50; repeat: true; running: root.visible && root.Window.active; onTriggered: root.time = (root.time + interval / 240000) % 1 }

    Blob { width: root.height * 0.72; x: root.width - width * 0.62 + root.wave(7, 0); y: -width * 0.36 + root.wave(5, 0.2); waves: 12; color: root.a; rotation: root.time * 360 }
    Blob { width: root.height * 0.5; x: -width * 0.4 + root.wave(6, 0.4); y: root.height - width * 0.66 + root.wave(8, 0); waves: 7; depth: 0.13; color: root.b; rotation: -root.time * 360 }
    Blob { width: root.height * 0.17; x: root.width * 0.72 + root.wave(9, 0.7); y: root.height * 0.66 + root.wave(7, 0.3); waves: 5; depth: 0.1; color: root.c; rotation: root.time * 720 }
}
