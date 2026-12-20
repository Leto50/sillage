import QtQuick

// A square image that opens into the title area. Sample the decoded texture directly.
Item {
    id: portrait
    required property string art
    readonly property bool accelerated: GraphicsInfo.api !== GraphicsInfo.Software
    Rectangle {
        anchors.fill: parent
        radius: T.radius * 2
        color: T.surface
        visible: picture.status !== Image.Ready
        ActionButton {
            anchors.centerIn: parent
            enabled: false
            glyph: "disc-3"
            size: T.title
        }
    }
    Image {
        id: picture
        source: portrait.art
        width: parent.height
        height: width
        sourceSize: width > 260 ? Qt.size(512, 512) : Qt.size(320, 320)
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        visible: !portrait.accelerated
    }
    ShaderEffect {
        anchors.fill: parent
        visible: portrait.accelerated && picture.status === Image.Ready
        property var source: picture
        property vector2d size: Qt.vector2d(width, height)
        property vector2d pixels: Qt.vector2d(Math.max(1, picture.paintedWidth), Math.max(1, picture.paintedHeight))
        property real radius: T.radius * 2
        property real tintStrength: T.artOpacity
        property real blur: T.theme.blur ? 1 : 0
        fragmentShader: "qrc:/shaders/portrait.frag.qsb"
    }
}
