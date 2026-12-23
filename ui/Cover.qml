import QtQuick
import QtQuick.Controls

Rectangle {
    id: c
    property string art: ""
    property bool round: false
    property int corner: T.radius
    property color outline: T.line
    // The picture grows inside its outline.
    property real zoom: 1
    // A halo around the cover reads the picture at a much smaller size.
    property bool radiant: false
    readonly property alias picture: im
    // The size to decode the picture at. A cover that changes its width needs one of its own.
    property int pixels: T.pixels(width)
    height: width
    radius: round ? width / 2 : Math.min(corner, width / 6)
    color: T.hover
    Glyph {
        anchors.centerIn: parent
        visible: im.status !== Image.Ready
        glyph: "disc-3"
        size: Math.min(c.width / 2, T.margin)
        opacity: T.muted
    }
    Image {
        id: im
        anchors.fill: parent
        source: c.art
        asynchronous: true
        sourceSize.width: c.pixels
        sourceSize.height: c.pixels
        fillMode: Image.PreserveAspectCrop
        opacity: status === Image.Ready ? 1 : 0
        Behavior on opacity {
            enabled: T.slow > 0
            NumberAnimation {
                duration: T.slow
                easing.type: T.curve
            }
        }
        layer.enabled: status === Image.Ready && GraphicsInfo.api !== GraphicsInfo.Software
        layer.smooth: true
        layer.mipmap: c.radiant
        layer.effect: ShaderEffect {
            fragmentShader: "qrc:/shaders/round.frag.qsb"
            property real radius: c.radius
            property real zoom: c.zoom
            property vector2d extent: Qt.vector2d(c.width, c.height)
        }
    }
    Rectangle {
        anchors.fill: parent
        radius: parent.radius
        color: "transparent"
        border.color: c.outline
        border.width: T.border
    }
}
