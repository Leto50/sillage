import QtQuick

Text {
    // Names come from the source, and show as they are written.
    textFormat: Text.PlainText
    color: T.text
    font.family: T.family
    font.pixelSize: T.body
    elide: Text.ElideRight
    verticalAlignment: Text.AlignVCenter
}
