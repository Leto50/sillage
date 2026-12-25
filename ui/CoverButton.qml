import QtQuick

// A round button over a picture. It is made of the same glass as the toolbar.
GlassButton {
    id: button
    // The picture that it lies on. Without one, without blur or without shaders, a fill keeps the icon
    // readable.
    property Item below: null
    readonly property bool clear: !!below && T.theme.blur && GraphicsInfo.api !== GraphicsInfo.Software
        && GraphicsInfo.api !== GraphicsInfo.Unknown && GraphicsInfo.api !== GraphicsInfo.Null
    property bool mediaTarget: true
    fill: clear ? Qt.alpha(T.surface, 0) : T.overlay
    airy: false
    // Only the cards under the pointer and the keyboard focus have one.
    Loader {
        anchors.fill: parent
        z: -2
        active: button.clear && button.visible
        sourceComponent: Lens { picture: button.below }
    }
}
