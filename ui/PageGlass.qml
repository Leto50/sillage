import QtQuick

Item {
    id: pane
    objectName: "pageGlass"
    required property string art
    required property real radius
    readonly property bool accelerated: GraphicsInfo.api !== GraphicsInfo.Software
        && GraphicsInfo.api !== GraphicsInfo.Null && GraphicsInfo.api !== GraphicsInfo.Unknown
        && glass.status !== ShaderEffect.Error
    readonly property color primary: T.theme.accent
    readonly property bool hasPalette: picture.status === Image.Ready
    Image {
        id: picture
        objectName: "backdrop"
        visible: false
        asynchronous: true
        sourceSize: Qt.size(128, 128)
        source: T.theme.showBackdrop && pane.art ? player.artwork(pane.art, 128) : ""
    }
    // Average local colours once per cover. Mipmaps plus a positive LOD bias
    // would average the whole image before the shader could weight its colours.
    ShaderEffect {
        id: swatches
        width: 32
        height: width
        visible: false
        fragmentShader: "qrc:/shaders/soften.frag.qsb"
        property var cover: picture
        property real gap: 0.012
        property real detail: 0
        property real vividness: 1
        layer.enabled: pane.accelerated && pane.hasPalette
        layer.textureSize: Qt.size(width, height)
        layer.smooth: true
        layer.format: ShaderEffectSource.RGBA16F
    }
    Rectangle {
        anchors.fill: parent
        visible: !pane.accelerated
        radius: pane.radius
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.tint(T.bg, Qt.alpha(pane.primary, 0.18)) }
            GradientStop { position: 0.64; color: T.bg }
            GradientStop { position: 1; color: Qt.tint(T.bg, Qt.alpha(pane.primary, 0.06)) }
        }
    }
    ShaderEffect {
        id: glass
        anchors.fill: parent
        visible: pane.accelerated
        fragmentShader: "qrc:/shaders/page.frag.qsb"
        property color base: T.bg
        property color primary: pane.primary
        property var tones: pane.hasPalette ? swatches : picture
        property real hasPalette: pane.hasPalette ? 1 : 0
        property vector2d extent: Qt.vector2d(width, height)
        property real radius: pane.radius
    }
}
