import QtQuick

// The glass of a button over a picture or of the floating player over a light page.
Item {
    id: lens
    required property Item picture
    property real radius: T.pill
    // Height above the page, relative to a menu. A button lies on the picture itself.
    property real rise: 0
    // The rim bends what lies around the glass into view.
    readonly property int around: T.gap
    // The part of the picture that it shows. The same item holds both, directly or not.
    readonly property rect spot: {
        let left = -picture.x - around, top = -picture.y - around;
        for (let at = lens; at && at !== picture.parent; at = at.parent) {
            left += at.x;
            top += at.y;
        }
        return Qt.rect(left, top, width + 2 * around, height + 2 * around);
    }
    Frost {
        id: blur
        source: lens.visible && able ? lens.picture : null
        area: lens.spot
    }
    ShaderEffect {
        id: pane
        anchors.fill: parent
        anchors.margins: -room
        visible: blur.able && status !== ShaderEffect.Error
        fragmentShader: "qrc:/shaders/glass.frag.qsb"
        property var frost: blur.picture
        property real radius: lens.radius
        property real rise: lens.rise
        property real room: 84 * rise
        property real pageLuminance: T.pageLuminance
        property size extent: Qt.size(width, height)
        property rect place: Qt.rect(lens.around / lens.spot.width, lens.around / lens.spot.height,
                                     lens.width / lens.spot.width, lens.height / lens.spot.height)
        property color base: T.bg
    }
    Rectangle {
        anchors.fill: parent
        visible: !pane.visible
        radius: lens.radius
        color: T.surface
    }
}
