import QtQuick

// The glass of a round button over a picture. It blurs what lies below it, as the groups of the
// toolbar do.
Item {
    id: lens
    required property Item picture
    // The rim bends what lies around the button into view.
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
        source: lens.picture
        area: lens.spot
    }
    ShaderEffect {
        anchors.fill: parent
        fragmentShader: "qrc:/shaders/glass.frag.qsb"
        property var frost: blur.picture
        property real radius: T.pill
        property real pageLuminance: T.pageLuminance
        property size extent: Qt.size(width, height)
        property rect place: Qt.rect(lens.around / (width + 2 * lens.around), lens.around / (height + 2 * lens.around),
                                     width / (width + 2 * lens.around), height / (height + 2 * lens.around))
        property color base: T.bg
    }
}
