import QtQuick

// The floating card samples only the strip it covers. The fixed player sits outside
// the page, so it uses the soft artwork already available to the window.
ShaderEffect {
    id: glass
    required property Item page
    required property Item host
    required property BackdropBlur backdrop
    required property real radius
    property real margin: T.fixed ? 0 : T.margin
    property vector2d extent: Qt.vector2d(parent.width, parent.height)
    property color surface: T.surface
    property var frost: T.fixed ? backdrop : strip
    property real level: T.fixed ? 0 : 3.25
    anchors.fill: parent
    anchors.margins: -margin
    fragmentShader: "qrc:/shaders/dock.frag.qsb"

    ShaderEffectSource {
        id: strip
        visible: false
        sourceItem: !T.fixed && glass.visible ? glass.page : null
        sourceRect: Qt.rect(glass.host.x - glass.page.x, glass.host.y - glass.page.y,
                            glass.host.width, glass.host.height)
        textureSize: Qt.size(Math.ceil(glass.host.width / 3), Math.ceil(glass.host.height / 3))
        mipmap: true
        smooth: true
    }
}
