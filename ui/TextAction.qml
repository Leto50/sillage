import QtQuick

// An action written as plain words after its icon, for what is needed now and then.
ActionButton {
    id: action
    size: 16
    spacing: 7
    rightPadding: 0
    implicitWidth: Math.ceil(leftPadding + implicitContentWidth)
    implicitHeight: 24
    focusPolicy: Qt.StrongFocus
    tint: hovered || visualFocus ? colors.text : colors.dim
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()
    topInset: -4
    bottomInset: -4
    leftInset: -8
    rightInset: -8
    background: Rectangle {
        color: "transparent"
        radius: T.radius
        border.width: action.visualFocus ? T.focusWidth : 0
        border.color: action.colors.focusRing
    }
}
