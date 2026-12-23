import QtQuick
import QtQuick.Controls

TextField {
    id: f
    implicitHeight: 41
    leftPadding: 14
    rightPadding: 14
    font.family: T.family
    font.pixelSize: T.body
    color: T.text
    placeholderTextColor: T.dim
    selectionColor: T.accent
    selectedTextColor: T.ink
    background: Rectangle {
        color: T.well
        radius: T.radius
        border.color: f.activeFocus ? T.focusRing : T.hair
        border.width: f.activeFocus && !T.immersive ? T.focusWidth : T.border
    }
}
