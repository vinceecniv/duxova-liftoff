import QtQuick

Text {
    property int weight: 400
    color: Look.text
    font.family: Look.font
    font.pixelSize: 15
    font.variableAxes: ({ wght: weight })
    wrapMode: Text.WordWrap
    textFormat: Text.PlainText
    linkColor: Look.primary
}
