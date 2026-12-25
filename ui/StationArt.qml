import QtQuick

// The surface of a station card or of a playlist. The artwork darkens, or dissolves into a tint of
// its own colours, wherever text lies on it. White text stays readable on every artwork and in every theme.
Item {
    id: surface
    enum Form { Tile, Wide, Strip, Band }
    required property string art
    required property int form
    property real radius: 0
    property bool lit: false
    // Stands for missing artwork.
    property string glyph: "audio-lines"
    // The small text on a tile, which the larger name follows, or all the text on a band. What lies
    // behind it never gets too light.
    property rect label
    readonly property bool accelerated: GraphicsInfo.api !== GraphicsInfo.Software
        && GraphicsInfo.api !== GraphicsInfo.Unknown && GraphicsInfo.api !== GraphicsInfo.Null
        && effect.status !== ShaderEffect.Error && averages.status !== ShaderEffect.Error
    readonly property bool ready: picture.status === Image.Ready
    // The artwork stands on the right, and the text on the left.
    readonly property bool aside: form === StationArt.Wide || form === StationArt.Band
    // A strip clears towards its end. On a light page it stays dark for its white text.
    readonly property color far: T.bg.hslLightness > 0.5 ? T.onLight.text : Qt.rgba(1, 1, 1, 0.03)

    // A trace of the theme colour takes the place of missing artwork, but not while it loads.
    readonly property color blank: art && picture.status !== Image.Error ? T.onDark.raised
        : Qt.tint(T.onDark.raised, Qt.alpha(T.glassAccent, 0.24))

    Rectangle {
        anchors.fill: parent
        visible: !surface.ready || effect.opacity < 1 || !surface.accelerated
        radius: surface.radius
        gradient: Gradient {
            orientation: surface.form === StationArt.Tile ? Gradient.Vertical : Gradient.Horizontal
            GradientStop { position: surface.form === StationArt.Tile ? 0.9 : 0.1; color: T.onDark.raised }
            GradientStop { position: surface.form === StationArt.Tile ? 0 : 1; color: surface.blank }
        }
        border.width: T.border
        border.color: Qt.alpha(T.onDark.text, surface.lit ? 0.3 : 0.13)
        ActionButton {
            visible: !surface.ready
            enabled: false
            x: surface.form === StationArt.Strip ? (surface.height - width) / 2
                : (surface.aside ? surface.width * 0.69 : surface.width / 2) - width / 2
            y: (surface.height - height) / (surface.form === StationArt.Tile ? 3 : 2)
            glyph: surface.glyph
            size: Math.round(Math.min(surface.height / 3, T.margin * 2))
            tint: T.onDark.text
        }
    }
    Image {
        id: picture
        // The effect draws the artwork. Without shaders it lies beside or under a plain gradient.
        visible: !surface.accelerated
        x: surface.aside ? surface.width - width : 0
        width: surface.aside ? surface.width * 0.62
            : surface.form === StationArt.Strip ? surface.height : surface.width
        height: surface.height
        source: surface.art
        asynchronous: true
        // A strip shows it at 80 px at most. The size differs from the one of a cover, because Qt
        // shares equal pictures and would drop the mipmaps.
        readonly property int pixels: surface.form === StationArt.Strip ? 160 : 520
        sourceSize: Qt.size(pixels, pixels)
        fillMode: Image.PreserveAspectCrop
        mipmap: true
    }
    Rectangle {
        anchors.fill: picture
        visible: !surface.accelerated && surface.ready && surface.form !== StationArt.Strip
        gradient: Gradient {
            orientation: surface.aside ? Gradient.Horizontal : Gradient.Vertical
            GradientStop {
                position: surface.aside ? 0 : 0.3
                color: surface.aside ? T.onDark.raised : "transparent"
            }
            GradientStop {
                position: surface.aside ? 0.6 : surface.label.y / Math.max(1, surface.height)
                color: surface.aside ? "transparent" : Qt.alpha(T.onDark.bg, 0.72)
            }
        }
    }
    // Local averages of the artwork, for its haze and its tint. They are drawn once per image.
    ShaderEffect {
        id: averages
        width: 32
        height: 32
        visible: false
        fragmentShader: "qrc:/shaders/soften.frag.qsb"
        property var cover: picture
        property real gap: 0.013
        property real detail: 0
        property real vividness: 0
        layer.enabled: surface.accelerated
        layer.textureSize: Qt.size(width, height)
        layer.smooth: true
        layer.mipmap: true
    }
    ShaderEffect {
        id: effect
        objectName: "stationSurface"
        anchors.fill: parent
        visible: surface.accelerated && surface.ready
        opacity: surface.ready ? 1 : 0
        fragmentShader: "qrc:/shaders/station.frag.qsb"
        property var cover: picture
        property var tones: averages
        property real radius: surface.radius
        property real form: surface.form
        property real glow: surface.lit ? 1 : 0
        property real zoom: surface.lit && T.fullMotion ? 1.025 : 1
        property real ratio: picture.implicitWidth / Math.max(1, picture.implicitHeight) || 1
        property rect label: surface.label
        property vector2d extent: Qt.vector2d(width, height)
        property color base: T.onDark.raised
        property color far: surface.far
        Behavior on opacity {
            enabled: T.slow > 0
            NumberAnimation { duration: T.slow; easing.type: T.curve }
        }
        Behavior on glow {
            enabled: T.fast > 0
            NumberAnimation { duration: T.fast; easing.type: T.curve }
        }
        Behavior on zoom {
            enabled: T.fullMotion
            NumberAnimation { duration: T.slow; easing.type: T.curve }
        }
    }
}
