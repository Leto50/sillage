import QtQuick
import QtQuick.Controls

TextField {
    id: f
    property QtObject colors: T
    implicitHeight: 41
    leftPadding: 14
    rightPadding: 14
    font.family: T.family
    font.pixelSize: T.body
    color: colors.text
    placeholderTextColor: colors.dim
    selectionColor: T.accent
    selectedTextColor: T.ink
    background: Rectangle {
        color: T.well
        radius: T.radius
        border.color: f.activeFocus ? f.colors.focusRing : f.colors.hair
        border.width: f.activeFocus && !T.immersive ? T.focusWidth : T.border
    }
}
