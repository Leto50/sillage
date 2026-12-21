import QtQuick

// Use the fullscreen switcher's icon states and the exit button's focus treatment.
GlassButton {
    fill: active ? colors.selection : "transparent"
    tint: active ? colors.mark : hovered ? colors.text : colors.dim
}
