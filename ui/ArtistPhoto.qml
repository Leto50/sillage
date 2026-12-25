import QtQuick

// The wide photo of an artist. It runs under the toolbar, dissolves into the page below it, and
// stays behind while the page scrolls over it.
Item {
    id: hero
    property QtObject colors: T
    required property string art
    // How far the page has moved over the photo.
    property real passed: 0
    readonly property int status: picture.status
    readonly property bool shown: picture.status === Image.Ready
    readonly property bool accelerated: GraphicsInfo.api !== GraphicsInfo.Software
        && GraphicsInfo.api !== GraphicsInfo.Null && GraphicsInfo.api !== GraphicsInfo.Unknown
        && effect.status !== ShaderEffect.Error
    // Goes from 0 to 1 when the photo arrives.
    property real arrival: 0
    readonly property real presence: arrival * Math.max(0, 1 - passed / Math.max(1, height * 0.72))
    onShownChanged: {
        arriving.stop();
        if (shown)
            arriving.start();
        else
            arrival = 0;
    }
    NumberAnimation {
        id: arriving
        target: hero
        property: "arrival"
        from: 0
        to: 1
        duration: T.slow * 2.8
        easing.type: T.curve
    }

    Image {
        id: picture
        // Read again only when the window grows or shrinks by a large step.
        readonly property int edge: 480 * Math.ceil(Math.max(hero.width, hero.height * 16 / 9)
            * Screen.devicePixelRatio / 480)
        anchors.fill: parent
        visible: !hero.accelerated
        opacity: hero.presence
        asynchronous: true
        source: hero.art && edge > 0 ? player.artwork(hero.art, edge) : ""
        sourceSize: Qt.size(edge, Math.round(edge * 9 / 16))
        fillMode: Image.PreserveAspectCrop
        verticalAlignment: Image.AlignTop
        // Without shaders, the photo ends in the plain colour of the page.
        Rectangle {
            anchors.fill: parent
            visible: !hero.accelerated
            gradient: Gradient {
                GradientStop { position: 0.3; color: Qt.alpha(hero.colors.bg, 0) }
                GradientStop { position: 0.66; color: Qt.alpha(hero.colors.bg, 0.72) }
                GradientStop { position: 1; color: hero.colors.bg }
            }
        }
    }
    ShaderEffect {
        id: effect
        objectName: "artistPhoto"
        anchors.fill: parent
        visible: hero.accelerated && hero.presence > 0
        opacity: hero.presence
        fragmentShader: "qrc:/shaders/hero.frag.qsb"
        property var photo: picture
        property real zoom: 1.035 - 0.035 * hero.arrival
        property real ratio: picture.implicitWidth / Math.max(1, picture.implicitHeight) || 1
        property vector2d extent: Qt.vector2d(width, Math.max(1, height))
        property color veil: T.pageLuminance > 0 ? "#fefdfb" : "#0a070c"
    }
}
