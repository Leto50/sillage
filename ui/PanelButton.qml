import QtQuick

// Use the fullscreen switcher's icon states and the exit button's focus treatment.
GlassButton {
    fill: active ? T.selection : "transparent"
    tint: active ? T.mark : hovered ? T.text : T.dim
}
