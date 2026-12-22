import QtQuick
import QtQuick.Controls

Rectangle {
    id: c
    property string art: ""
    property bool round: false
    property int corner: T.radius
    property color outline: T.line
    property int pixels: width > 200 ? 512 : width > 80 ? 320 : 100
    height: width
    radius: round ? width / 2 : Math.min(corner, width / 6)
    color: T.hover
    ActionButton {
        anchors.centerIn: parent
        visible: im.status !== Image.Ready
        enabled: false
        glyph: "disc-3"
        size: Math.min(c.width / 2, T.margin)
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
        layer.effect: ShaderEffect {
            fragmentShader: "qrc:/shaders/round.frag.qsb"
            property real radius: c.radius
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
