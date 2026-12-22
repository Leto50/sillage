import QtQuick
import QtQuick.Controls.impl

// An icon in one colour, for the places that need no button around it.
IconImage {
    property string glyph: ""
    property int size: T.icon
    width: size
    height: size
    source: glyph ? "../assets/icons/" + glyph + ".svg" : ""
    sourceSize: Qt.size(size, size)
    color: T.text
}
