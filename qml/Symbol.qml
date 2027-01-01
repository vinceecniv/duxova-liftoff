import QtQuick

Text {
    property string icon
    property bool filled: false
    text: icon
    color: Look.soft
    font.family: "Material Symbols Rounded"
    font.pixelSize: 24
    font.variableAxes: ({ FILL: filled ? 1 : 0 })
    textFormat: Text.PlainText
    renderType: Text.NativeRendering  // the other ways leave gaps where the shapes of a symbol overlap
    Accessible.ignored: true
}
