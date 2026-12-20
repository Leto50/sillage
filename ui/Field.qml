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
        color: f.activeFocus ? T.surface : f.hovered ? T.glassHover : T.glass
        radius: T.row / 2
        border.color: f.activeFocus ? T.focusRing : f.hovered ? T.line : T.hairline
        border.width: f.activeFocus ? T.focusWidth : T.border
    }
}
