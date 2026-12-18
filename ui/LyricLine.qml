import QtQuick

// One lyric line. Lyrics are data and always render as plain text.
Item {
    id: line
    required property var modelData
    required property int index
    property bool sung: false
    property bool past: false
    property bool dimmed: false
    property bool seekable: false
    property bool focused: false
    readonly property bool timed: modelData.start >= 0
    readonly property bool canSeek: seekable && timed
    readonly property int restingSize: modelData.secondary ? T.body : T.body + 4
    readonly property int restingLeading: Math.round(restingSize * 1.45)
    // The sung line grows by one pixel of type size, from 0 (resting) to 1 (sung).
    property real growth: sung && T.fullMotion ? 1 : 0
    signal seek
    // Independent of the growth, so the list stays still unless the two sizes wrap differently.
    implicitHeight: modelData.text || modelData.gap ? label.lineCount * restingLeading + T.gap : T.gap
    Behavior on growth {
        enabled: T.slow > 0
        NumberAnimation {
            duration: T.slow
            easing.type: T.curve
        }
    }
    Accessible.role: canSeek ? Accessible.Button : Accessible.StaticText
    Accessible.name: modelData.gap ? qsTr("Instrumental") : modelData.text
    Accessible.description: canSeek ? qsTr("Play from this line") : ""
    Rectangle {
        anchors.fill: parent
        radius: T.radius
        color: hover.hovered && line.canSeek ? T.hover : "transparent"
        border.width: line.focused ? T.border : 0
        border.color: T.focusRing
    }
    // Qt's default text renderer keeps a large glyph for every character it has shown. Chinese
    // or Japanese lyrics bring thousands and cost hundreds of MiB, so lines use native glyphs,
    // which are far smaller. These turn jagged when transformed: each end of the growth is
    // drawn at its own size, and the line is a smooth texture only while it moves between them.
    Text {
        id: label
        readonly property real enlarged: font.pixelSize / line.restingSize
        x: T.gap
        y: Math.round(T.gap / 2)
        // The sung line may enter the margin that the list leaves on its right.
        width: Math.min(parent.width - 2 * T.gap, parent.width * line.restingSize / (line.restingSize + 1)) * enlarged
        // Room for scripts whose letters hang lower, which the texture would cut.
        height: Math.ceil(lineCount * lineHeight) + T.gap
        text: line.modelData.gap ? "• • •" : line.modelData.text
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        font.family: T.family
        font.pixelSize: line.growth > 0 ? line.restingSize + 1 : line.restingSize
        font.italic: line.modelData.secondary
        font.weight: Font.DemiBold
        lineHeightMode: Text.FixedHeight
        lineHeight: line.restingLeading * enlarged
        renderType: Text.NativeRendering
        color: line.sung || !line.dimmed ? T.text : T.dim
        opacity: !line.dimmed || line.sung ? 1 : line.past ? 0.45 : 0.7
        transformOrigin: Item.TopLeft
        scale: line.growth > 0 ? (line.restingSize + line.growth) / font.pixelSize : 1
        layer.enabled: scale !== 1
        layer.smooth: true
        Behavior on color {
            enabled: T.slow > 0
            ColorAnimation {
                duration: T.slow
                easing.type: T.curve
            }
        }
        Behavior on opacity {
            enabled: T.slow > 0
            NumberAnimation {
                duration: T.slow
                easing.type: T.curve
            }
        }
    }
    HoverHandler {
        id: hover
        enabled: line.canSeek
        cursorShape: Qt.PointingHandCursor
    }
    TapHandler {
        enabled: line.canSeek
        onTapped: line.seek()
    }
}
