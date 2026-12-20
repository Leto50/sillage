import QtQuick

// Cache the same colour-weighted blur as fullscreen, at browsing resolution.
ShaderEffect {
    required property bool active
    visible: false
    width: 96
    height: width
    fragmentShader: "qrc:/shaders/soften.frag.qsb"
    property var cover: artwork
    property real gap: 0.034
    property real detail: 0
    property real vividness: 1
    layer.enabled: active
    layer.textureSize: Qt.size(width, height)
    layer.smooth: true
}
