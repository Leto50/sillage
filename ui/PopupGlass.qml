import QtQuick

// The background of what opens over the window, such as a menu, a list, a dialog or a tooltip, and of
// the floating player in a light theme: glass that blurs what lies behind it, and its shadow. Without
// shaders it is a solid pane.
Item {
    id: glass
    // What shows through. It lies in the window, and never holds the glass itself.
    property Item source: win.contentItem
    property real radius: T.popupRadius
    // How much the window is dimmed behind a dialog.
    property real veil: 0
    // How far it is above the window, as a share of a menu. The shadow gets shorter with it.
    property real rise: 1
    // Whether the glass follows what changes behind it, which draws the window twice.
    property alias live: backdrop.live
    // The fullscreen scene is dark whatever the theme.
    readonly property real pageLuminance: T.immersive ? T.onDark.pageLuminance : T.pageLuminance
    readonly property bool pale: pageLuminance > 0
    readonly property bool frosted: backdrop.able && T.theme.blur
    // What moves in the window. A popup lies in the overlay, which has the place of the window.
    property Item holder: parent

    Frost {
        id: backdrop
        source: glass.frosted && glass.visible && glass.Window.window ? glass.source : null
        area: Qt.rect((glass.holder?.x ?? 0) - glass.source.x, (glass.holder?.y ?? 0) - glass.source.y,
                      glass.width, glass.height)
        reach: 12
        shrink: 9
    }
    ShaderEffect {
        id: pane
        anchors.fill: parent
        anchors.margins: -room
        visible: backdrop.able && status !== ShaderEffect.Error
        fragmentShader: "qrc:/shaders/popup.frag.qsb"
        property var frost: backdrop.picture
        property real radius: glass.radius
        // For the shadow around the glass.
        property real room: 84 * glass.rise
        property real rise: glass.rise
        property real pageLuminance: glass.pageLuminance
        property real veil: glass.veil
        property real density: !glass.frosted ? 1 : glass.pale ? 0.85 : 0.72
        property size extent: Qt.size(width, height)
        property color ground: win.color
        property color tone: Qt.tint(T.surface, Qt.rgba(1, 1, 1, glass.pale ? 0.6 : 0.09))
        property color shade: T.surface
    }
    Rectangle {
        anchors.fill: parent
        visible: !pane.visible
        radius: glass.radius
        color: T.surface
        border.color: T.line
        border.width: T.border
    }
}
