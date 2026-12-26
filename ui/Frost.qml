import QtQuick

// What lies behind a pane of glass, as a small blurred picture for the shader of that glass. It is
// drawn again only when something changes there, or when the pane moves if it is not `live`.
Item {
    id: frost
    // Without one, nothing is drawn.
    property Item source: null
    required property rect area
    // One reading of the blur every so many pixels. Its deviation is two and a half times as much.
    property real reach: 4.5
    // So many pixels of the area make one of the picture.
    property int shrink: 6
    property bool live: true
    readonly property alias picture: blurred
    readonly property bool able: accelerated && blurred.status !== ShaderEffect.Error
    readonly property bool accelerated: GraphicsInfo.api !== GraphicsInfo.Software
        && GraphicsInfo.api !== GraphicsInfo.Unknown && GraphicsInfo.api !== GraphicsInfo.Null

    onSourceChanged: sharp.scheduleUpdate()
    onAreaChanged: sharp.scheduleUpdate()

    ShaderEffectSource {
        id: sharp
        live: frost.live
        sourceItem: frost.source
        sourceRect: frost.area
        textureSize: Qt.size(Math.ceil(frost.area.width), Math.ceil(frost.area.height))
        visible: false
        mipmap: true
        smooth: true
    }
    ShaderEffect {
        id: blurred
        visible: false
        width: Math.ceil(frost.area.width / frost.shrink)
        height: Math.ceil(frost.area.height / frost.shrink)
        fragmentShader: "qrc:/shaders/frost.frag.qsb"
        property var page: sharp
        property vector2d gap: Qt.vector2d(frost.reach / Math.max(1, frost.area.width),
                                           frost.reach / Math.max(1, frost.area.height))
        // Switching the layer off and on again would leave the glass with a stale, black texture.
        // It costs nothing while no source feeds it.
        layer.enabled: frost.accelerated
        layer.textureSize: Qt.size(width, height)
        layer.smooth: true
    }
}
