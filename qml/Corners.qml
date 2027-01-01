import QtQuick

// Round corners for what lies under it, in the colour around it: no mask, so it works without a graphics card.
Canvas {
    property color around: Look.surface
    property real radius: 14
    anchors.margins: -1
    onAroundChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onPaint: {
        const c = getContext("2d")
        c.reset(); c.fillStyle = around; c.fillRect(0, 0, width, height); c.globalCompositeOperation = "destination-out"
        c.beginPath(); c.roundedRect(1, 1, width - 2, height - 2, radius, radius); c.fill()
    }
}
