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
    signal seek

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
    implicitHeight: modelData.text || modelData.gap ? label.implicitHeight + T.gap : T.gap
    Accessible.role: canSeek ? Accessible.Button : Accessible.StaticText
    Accessible.name: modelData.gap ? qsTr("Instrumental") : modelData.text
    Accessible.description: canSeek ? qsTr("Play from this line") : ""
    Accessible.onPressAction: if (canSeek) seek()
    // The words themselves answer the pointer. Only the keyboard cursor adds a mark.
    Rectangle {
        visible: line.focused
        x: line.immersive ? T.gap / 2 : 0
        anchors.verticalCenter: label.verticalCenter
        width: T.border * 3
        height: label.height * 0.62
        radius: width / 2
        color: T.focusRing
    }
    Text {
        id: label
        x: line.indent
        y: T.gap / 2
        width: parent.width - line.indent - T.gap
        text: line.modelData.gap ? "• • •" : line.karaoke ? line.highlightedText() : line.modelData.text
        textFormat: line.karaoke ? Text.StyledText : Text.PlainText
        wrapMode: Text.Wrap
        font.family: T.family
        font.pixelSize: line.immersive ? line.typeSize * (line.modelData.secondary ? 0.7 : 1)
            : line.modelData.secondary ? T.body : T.body + 4
        font.italic: line.modelData.secondary
        font.weight: line.immersive ? Font.Bold : Font.DemiBold
        color: line.immersive ? "white" : line.sung || !line.dimmed ? T.text : T.dim
        opacity: !line.dimmed || line.sung || line.focused || line.lit && !line.immersive ? 1
            : line.lit ? 0.86
            : line.immersive ? Math.max(line.browsing ? 0.42 : 0.13, (line.past ? 0.52 : 0.72) - line.distance * 0.135)
            : line.past ? 0.45 : 0.7
        transformOrigin: Item.Left
        scale: line.immersive ? (line.sung || !line.dimmed || !T.fullMotion ? 1 : line.lit ? 0.94 : 0.91)
            : line.sung && T.fullMotion ? 1.04 : 1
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
        Behavior on scale {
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
