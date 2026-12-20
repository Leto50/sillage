import QtQuick

// Cache the fullscreen palette at low resolution. Only a new cover changes the texture.
Item {
    id: wash
    required property string art
    Image {
        id: image
        visible: false
        source: wash.art
        asynchronous: true
        mipmap: true
        sourceSize: Qt.size(256, 256)
    }
    ShaderEffect {
        anchors.fill: parent
        opacity: image.status === Image.Ready ? T.artOpacity : 0
        Behavior on opacity {
            enabled: T.fast > 0
            NumberAnimation { duration: T.slow || T.fast; easing.type: T.curve }
        }
        fragmentShader: "qrc:/shaders/soften.frag.qsb"
        property var cover: image
        property real gap: 0.024
        property real detail: 2
        property real vividness: 1
        layer.enabled: image.status === Image.Ready
        layer.textureSize: Qt.size(96, 96)
        layer.smooth: true
    }
}
