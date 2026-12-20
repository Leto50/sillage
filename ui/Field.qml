import QtQuick
import QtQuick.Controls

TextField {
    id: f
    implicitHeight: T.row
    leftPadding: T.pad
    rightPadding: T.pad
    font.family: T.family
    font.pixelSize: T.body
    color: T.text
    placeholderTextColor: T.dim
    selectionColor: T.accent
    selectedTextColor: T.ink
    background: Rectangle {
        color: f.activeFocus ? T.surface : T.hover
        radius: T.radius
        border.color: f.activeFocus ? T.focusRing : T.line
        border.width: f.activeFocus && !T.immersive ? T.focusWidth : T.border
    }
}
