import QtQuick

// All three columns sample one field in window coordinates.
Loader {
    id: field
    required property BackdropBlur paletteImage
    required property real start
    property real strength: 1
    anchors.fill: parent
    active: paletteImage.active
    sourceComponent: ShaderEffect {
        property var paletteImage: field.paletteImage
        property real strength: field.strength
        property real dark: T.bg.hslLightness === 0 ? 1 : 0
        property vector2d span: Qt.vector2d(field.start / win.width, width / win.width)
        fragmentShader: "qrc:/shaders/atmosphere.frag.qsb"
    }
}
