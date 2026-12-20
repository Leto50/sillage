import QtQuick

// Only locally generated, escaped word highlighting uses styled text.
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
    property bool immersive: false
    property int typeSize: T.title
    readonly property int indent: immersive ? T.margin * 0.75 : T.gap
    property int distance: 0
    // The reader is pointing at the lyrics, so keep every line legible.
    property bool browsing: false
    property bool pointing: true
    readonly property bool lit: hover.hovered && canSeek && pointing
    readonly property bool karaoke: immersive && sung && modelData.words.length > 0
    property int through: -1
    readonly property int restingSize: immersive ? Math.round(typeSize * (modelData.secondary ? 0.7 : 1))
        : modelData.secondary ? T.body : T.mediaTitle
    readonly property int restingLeading: Math.round(restingSize * 1.45)
    // In the panel, the sung line grows by one pixel of type size, from 0 (resting) to 1 (sung).
    property real growth: !immersive && sung && T.fullMotion ? 1 : 0
    // In fullscreen, the sung line has the full type size and the others step back from it.
    property real recession: !immersive || sung || !dimmed || !T.fullMotion ? 1 : lit ? 0.94 : 0.91
    signal seek
    Behavior on growth {
        enabled: T.slow > 0
        NumberAnimation {
            duration: T.slow
            easing.type: T.curve
        }
    }
    Behavior on recession {
        enabled: T.slow > 0
        NumberAnimation {
            duration: T.slow
            easing.type: T.curve
        }
    }

    // Ask the shared timeline at the next supplied word boundary. Never divide
    // a line into guessed time slots or run a second playback clock.
    function highlight() {
        boundary.stop();
        if (!karaoke || !visible) {
            through = -1;
            return;
        }
        const now = lyrics.timeMs();
        const words = modelData.words;
        let current = -1;
        for (let i = 0; i < words.length; ++i) {
            if (words[i].start > now) {
                if (lyrics.running) {
                    boundary.interval = words[i].start - now;
                    boundary.start();
                }
                break;
            }
            current = i;
        }
        through = current;
    }
    function highlightedText() {
        const words = modelData.words;
        let result = "";
        for (let i = 0; i < words.length; ++i) {
            if (i === through + 1)
                result += "<font color='#a5a9b5'>";
            result += words[i].text.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;");
        }
        return through + 1 < words.length ? result + "</font>" : result;
    }
    onKaraokeChanged: highlight()
    onVisibleChanged: highlight()
    Connections {
        target: lyrics
        enabled: line.karaoke
        function onProgressed() { line.highlight() }
    }
    Timer {
        id: boundary
        onTriggered: line.highlight()
    }
    // Independent of the growth, so the list stays still unless the two sizes wrap differently.
    implicitHeight: !modelData.text && !modelData.gap ? T.gap
        : (immersive ? Math.ceil(label.implicitHeight) : label.lineCount * restingLeading) + T.gap
    Accessible.role: canSeek ? Accessible.Button : Accessible.StaticText
    Accessible.name: modelData.gap ? qsTr("Instrumental") : modelData.text
    Accessible.description: canSeek ? qsTr("Play from this line") : ""
    Accessible.onPressAction: if (canSeek) seek()
    // The words themselves answer the pointer. Only the keyboard cursor adds a mark.
    Rectangle {
        visible: line.focused
        x: line.immersive ? T.gap / 2 : 0
        anchors.verticalCenter: parent.verticalCenter
        width: T.border * 3
        // A blank line between stanzas has no text height of its own.
        height: Math.max(T.gap, (parent.height - T.gap) * 0.62)
        radius: width / 2
        color: T.focusRing
    }
    // Qt's default text renderer keeps a large glyph for every character it has shown. Chinese
    // or Japanese lyrics bring thousands and cost hundreds of MiB, so lines use native glyphs,
    // which are far smaller. These turn jagged when transformed, so the sung line is drawn at its
    // own size and any scaled line is a smooth texture: in the panel only while it moves between
    // two sizes, in fullscreen as long as it stands back.
    Text {
        id: label
        readonly property real enlarged: font.pixelSize / line.restingSize
        // In the panel, the sung line may enter the margin that the list leaves on its right.
        readonly property real room: line.immersive ? parent.width - line.indent - T.gap
            : Math.min(parent.width - 2 * T.gap, parent.width * line.restingSize / (line.restingSize + 1)) * enlarged
        // Some letters, such as an italic j, start before their own position. The padding keeps
        // them inside the texture and the offset keeps the words on the indent at any scale.
        leftPadding: Math.ceil(line.restingSize * 0.3)
        rightPadding: leftPadding
        x: line.indent - leftPadding * scale
        y: Math.round(T.gap / 2)
        width: room + leftPadding + rightPadding
        // Room for scripts whose letters hang lower, which the texture would cut.
        height: line.immersive ? implicitHeight : Math.ceil(lineCount * lineHeight) + T.gap
        text: line.modelData.gap ? "• • •" : line.karaoke ? line.highlightedText() : line.modelData.text
        textFormat: line.karaoke ? Text.StyledText : Text.PlainText
        wrapMode: Text.Wrap
        font.family: T.family
        font.pixelSize: line.growth > 0 ? line.restingSize + 1 : line.restingSize
        font.italic: line.modelData.secondary
        font.weight: line.immersive || line.sung ? Font.Bold : Font.DemiBold
        lineHeightMode: line.immersive ? Text.ProportionalHeight : Text.FixedHeight
        lineHeight: line.immersive ? 1 : line.restingLeading * enlarged
        renderType: Text.NativeRendering
        color: line.immersive ? "white" : line.sung || !line.dimmed ? T.text : T.dim
        opacity: !line.dimmed || line.sung || line.focused || line.lit && !line.immersive ? 1
            : line.lit ? 0.86
            : line.immersive ? Math.max(line.browsing ? 0.42 : 0.13, (line.past ? 0.52 : 0.72) - line.distance * 0.135)
            : Math.max(line.browsing ? 0.7 : 0.45, (line.past ? 0.65 : 0.9) - line.distance * 0.1)
        transformOrigin: line.immersive ? Item.Left : Item.TopLeft
        scale: line.growth > 0 ? (line.restingSize + line.growth) / font.pixelSize : line.recession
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
        cursorShape: line.pointing ? Qt.PointingHandCursor : Qt.BlankCursor
    }
    TapHandler {
        enabled: line.canSeek
        onTapped: line.seek()
    }
}
