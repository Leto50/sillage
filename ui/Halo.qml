import QtQuick
import QtQuick.Window

// The light that a cover spreads around itself, or its shadow. This item has the size of the shape
// that shines, and lies behind the covers. Without shaders there is no light.
Item {
    id: halo
    // It must be `radiant`. There is none while a card has no picture.
    property Cover cover: null
    property real radius: 0
    // The standard deviation of the blur, in pixels. Beyond twice as much, nothing is left to see.
    property real blur: 32
    property real vivid: 1
    property real light: 1
    // Takes the place of the colours of the picture, for a shadow.
    property color shade: "transparent"
    readonly property bool accelerated: GraphicsInfo.api !== GraphicsInfo.Software
        && GraphicsInfo.api !== GraphicsInfo.Null && GraphicsInfo.api !== GraphicsInfo.Unknown

    // The cover rounds its picture in a layer, which exists only once the picture is there. An
    // effect that met the picture before would keep reading it without the mipmaps of the layer.
    Loader {
        anchors.fill: parent
        anchors.margins: -2 * halo.blur
        active: halo.accelerated && halo.cover?.picture.status === Image.Ready
        sourceComponent: ShaderEffect {
            visible: status !== ShaderEffect.Error
            opacity: halo.cover?.picture.opacity ?? 0
            fragmentShader: "qrc:/shaders/halo.frag.qsb"
            property var picture: halo.cover?.picture ?? null
            property real reach: 2 * halo.blur
            property real radius: halo.radius
            property real vivid: halo.vivid
            property real light: halo.light
            property color shade: halo.shade
            property vector2d extent: Qt.vector2d(width, height)
            // The mipmap where the picture is eight pixels wide.
            property real blur: Math.log2(Math.max(8, (halo.cover?.width ?? 0) * Screen.devicePixelRatio) / 8)
        }
    }
}
