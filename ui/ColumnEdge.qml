import QtQuick

// A column continues under the page and fades there, so that its tint reaches the page and
// surrounds its round corners. The strips above and below the page show the fade.
ColumnSurface {
    id: edge
    // 1 beside an open column, 0 when the column is closed or lies over the page.
    required property real presence
    // The corner radius of the page.
    required property real corner
    // The window behind both.
    required property color outside
    property bool onRight: false
    // The two overlap, so that no line shows between them at a fractional display scale.
    readonly property int overlap: 1
    // The tint stays whole across the gap and the corner of the page.
    readonly property real whole: overlap + T.gap + corner
    width: whole + 13 * T.gap
    opacity: presence
    visible: presence > 0 && !T.solidColumns && !T.immersive

    // The colour that this tint gives to what lies under it, beside the page.
    function over(color, level) {
        return Qt.tint(color, Qt.alpha(toneAt(level), presence));
    }

    Rectangle {
        anchors.fill: parent
        rotation: edge.onRight ? 180 : 0
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: edge.whole / edge.width; color: Qt.alpha(edge.outside, 0) }
            GradientStop { position: 1; color: edge.outside }
        }
    }
}
