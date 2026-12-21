import QtQuick

// A rounded button on the artwork. The scene draws its glass, or else it gets a fill as dark as
// what surrounds it.
ActionButton {
    id: button
    property color fill: T.shade
    readonly property real round: T.pill
    background: Rectangle {
        radius: T.pill
        color: button.fill.a ? Qt.alpha(button.fill, Math.min(1, button.fill.a
            + (button.hovered ? 0.2 : 0))) : button.hovered ? button.colors.hover : "transparent"
        border.width: button.visualFocus ? T.border * 2 : 0
        border.color: button.colors.focusRing
        Behavior on color {
            enabled: T.fast > 0
            ColorAnimation {
                duration: T.fast
                easing.type: T.curve
            }
        }
    }
}
