import QtQuick

// Feed a stationary view of the page to the existing fullscreen card shader.
// Only the rectangle behind the floating player needs a texture.
ShaderEffect {
    id: glass
    required property Item page
    required property Item host
    required property real radius
    anchors.fill: parent
    fragmentShader: "qrc:/shaders/immersive.frag.qsb"
    // That shader paints its whole rectangle, so trim it to let the page show around the corners.
    layer.enabled: visible
    layer.smooth: true
    layer.effect: ShaderEffect {
        fragmentShader: "qrc:/shaders/trim.frag.qsb"
        property real radius: glass.radius
        property size extent: Qt.size(glass.width, glass.height)
    }

    property real phase: 0
    property real blur: 1
    property real veil: 0
    property real beside: 0
    property real cardRadius: radius
    property real grain: 0
    property size extent: Qt.size(width, height)
    property vector2d heading: Qt.vector2d(1, 0)
    property rect card: Qt.rect(0, 0, width, height)
    property rect place: card
    property rect paneA
    property rect paneB
    property rect paneC
    property rect paneD
    property vector4d paneRadii
    property vector4d paneOpacities
    property var cover: strip
    property var soft: frosted
    property var frost: frosted
    property var hazy: frosted

    ShaderEffectSource {
        id: strip
        sourceItem: glass.visible ? glass.page : null
        sourceRect: Qt.rect(glass.host.x - glass.page.x, glass.host.y - glass.page.y,
                            glass.width, glass.height)
        textureSize: Qt.size(Math.ceil(glass.width), Math.ceil(glass.height))
        visible: false
        mipmap: true
        smooth: true
    }
    Item {
        id: frosted
        visible: false
        width: Math.ceil(glass.width / 6)
        height: Math.ceil(glass.height / 6)
        ShaderEffect {
            anchors.fill: parent
            fragmentShader: "qrc:/shaders/soften.frag.qsb"
            property var cover: strip
            property real gap: 0.009
            property real detail: 1.5
            property real vividness: 0
        }
        // Keep a trace of the current artwork on an otherwise empty page.
        Image {
            anchors.fill: parent
            source: glass.visible && T.theme.showBackdrop ? n.now.art || "" : ""
            asynchronous: true
            sourceSize: Qt.size(8, 8)
            smooth: true
            opacity: T.artOpacity
        }
        // Always on: the shader above loses a texture that is dropped while the player is hidden.
        // A hidden player reads nothing, so nothing is drawn.
        layer.enabled: true
        layer.textureSize: Qt.size(width, height)
        layer.smooth: true
    }
}
