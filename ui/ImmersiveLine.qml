import QtQuick

// A line of the lyrics on the fullscreen scene. The sung one has the full type size, and the others
// step back from it.
// Only locally generated, escaped word highlighting uses styled text.
LyricLine {
    id: line
    readonly property int indent: T.margin * 0.75
    readonly property int distance: list.follow && list.synced ? Math.abs(index - Math.max(0, lyrics.current)) : 0
    readonly property int size: Math.round(list.typeSize * (modelData.secondary ? 0.7 : 1))
    readonly property bool karaoke: sung && modelData.words.length > 0
    // The last word sung so far.
    property int through: -1
    property real recession: sung || !list.synced || !T.fullMotion ? 1 : lit ? 0.94 : 0.91
    Behavior on recession {
        enabled: T.slow > 0
        NumberAnimation {
            duration: T.slow
            easing.type: T.curve
        }
    }
    implicitHeight: blank ? T.gap : Math.ceil(label.implicitHeight) + T.gap
    // Fade lines that would otherwise be cut through the middle of a word.
    // Keep the full viewport readable when scrolling by hand.
    opacity: {
        if (!list.follow || !list.synced || sung)
            return 1;
        const top = y - list.contentY;
        const clearance = Math.min(top, list.height - top - height);
        return Math.max(0, Math.min(1, 0.6 + clearance / list.typeSize));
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

    // The words themselves answer the pointer. Only the keyboard cursor adds a mark.
    Rectangle {
        visible: line.focused
        x: T.gap / 2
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
    // own size and a line that stands back is a smooth texture.
    Text {
        id: label
        // Some letters, such as an italic j, start before their own position. The padding keeps
        // them inside the texture and the offset keeps the words on the indent at any scale.
        leftPadding: Math.ceil(line.size * 0.3)
        rightPadding: leftPadding
        x: line.indent - leftPadding * scale
        y: Math.round(T.gap / 2)
        width: parent.width - line.indent - T.gap + leftPadding + rightPadding
        text: line.karaoke ? line.highlightedText() : line.words
        textFormat: line.karaoke ? Text.StyledText : Text.PlainText
        wrapMode: Text.Wrap
        font.family: T.family
        font.pixelSize: line.size
        font.italic: line.modelData.secondary
        font.weight: Font.Bold
        renderType: Text.NativeRendering
        color: "white"
        opacity: !line.list.synced || line.sung || line.focused ? 1 : line.lit ? 0.86
            : Math.max(line.list.browsing ? 0.42 : 0.13, (line.past ? 0.52 : 0.72) - line.distance * 0.135)
        transformOrigin: Item.Left
        scale: line.recession
        layer.enabled: scale !== 1
        layer.smooth: true
        Behavior on opacity {
            enabled: T.slow > 0
            NumberAnimation {
                duration: T.slow
                easing.type: T.curve
            }
        }
    }
}
