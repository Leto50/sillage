import Sillage 1.0
import QtQuick

// The lines of the current song. The list follows the sung one until the reader scrolls or moves
// the keyboard cursor. The lines and their timing come from the shared `lyrics` engine.
ListView {
    id: lines
    // Room before the words, where the panel marks the keyboard cursor.
    property int indent: 0
    // The type size of the sung line, on the scene.
    property int typeSize: T.title
    property bool immersive: false
    // False once the pointer has rested long enough to hide.
    property bool pointing: true
    readonly property bool synced: lyrics.status === Lyrics.Synced
    readonly property bool readable: synced || lyrics.status === Lyrics.Plain
    // Why there is nothing to read.
    readonly property string absence: {
        if (!n.now.title)
            return qsTr("Nothing is playing");
        switch (lyrics.status) {
        case Lyrics.Loading:
            return qsTr("Loading lyrics…");
        case Lyrics.Unsupported:
            return qsTr("This source does not provide lyrics.");
        case Lyrics.Unavailable:
            return qsTr("No lyrics are available for this track.");
        case Lyrics.Failed:
            return qsTr("Lyrics could not be loaded.");
        default:
            return "";
        }
    }
    // The reader is pointing at the lyrics, so keep every line legible.
    readonly property bool browsing: overLines.hovered && pointing
    // Why no line lights up.
    readonly property string notice: lyrics.status !== Lyrics.Plain ? "" : lyrics.timingRejected
        ? qsTr("The source timing does not match this recording, so these lyrics are not synchronized.")
        : qsTr("These lyrics are not synchronized.")
    readonly property bool away: synced && !follow && lyrics.current >= 0
    property bool follow: true
    property int cursor: -1
    // The keyboard is on the sung line until it chooses another one.
    readonly property int marked: cursor >= 0 ? cursor : Math.max(0, lyrics.current)
    // It starts in the middle of what shows when the list does not follow the song.
    onActiveFocusChanged: cursor = !activeFocus || follow && synced ? -1 : lineAt(contentY + height / 2)
    // The line there, or the one after the space that is there.
    function lineAt(place) {
        return Math.max(indexAt(1, place), indexAt(1, place + spacing));
    }

    function reveal(index, animate) {
        if (immersive && synced)
            index = Math.max(0, index);
        if (index < 0 || index >= count || !visible)
            return;
        scroller.stop();
        const from = contentY;
        positionViewAtIndex(index, ListView.Center);
        if (!animate || T.slow === 0 || Math.abs(from - contentY) > height)
            return;
        const to = contentY;
        contentY = from;
        scroller.to = to;
        scroller.restart();
    }
    function recenter() {
        if (follow && synced)
            reveal(lyrics.current, false);
    }
    function resume() {
        follow = true;
        cursor = -1;
        reveal(lyrics.current, true);
    }
    function moveCursor(delta) {
        if (!count)
            return;
        cursor = Math.max(0, Math.min(count - 1, marked + delta));
        follow = false;
        reveal(cursor, true);
    }
    function seekCursor() {
        if (!lyrics.canSeek)
            return;
        lyrics.seekTo(marked);
        resume();
    }

    // From 0 while the reader looks through the lines to 1 while the list follows the song.
    property real settled: follow && synced && !browsing ? 1 : 0
    Behavior on settled {
        enabled: T.slow > 0
        NumberAnimation {
            duration: T.slow
            easing.type: T.curve
        }
    }
    // How much of a line remains near an end that hides more of them. While the list follows the
    // song, its lines dissolve there and are gone before the edge cuts them. For a reader who looks
    // through them, only a line that is being cut fades.
    function presence(top, bottom) {
        const half = (bottom - top) / 2, middle = (top + bottom) / 2 - contentY;
        const tuck = half * (0.35 + 0.65 * settled);
        const zone = Math.max(T.gap, half * 0.65 + (height * 0.15 - half * 1.65) * settled);
        const share = (distance, more) => more < 1 ? 1 : (distance - tuck) / Math.min(zone, more);
        return Math.max(0, Math.min(1, share(middle, contentY + topMargin - originY),
            share(height - middle, originY + contentHeight - contentY - height)));
    }

    visible: readable
    clip: true
    // Native glyphs snap to whole pixels, so rows must sit on them to scroll together.
    spacing: immersive ? Math.round(typeSize * 0.46) : 0
    // The sung line stays in the middle up to the last one. In the panel the first one starts at
    // the top.
    topMargin: !immersive ? T.gap : synced ? Math.round(height / 2) : 0
    bottomMargin: synced ? Math.round(height / 2) : immersive ? 0 : T.gap
    model: lyrics.lines
    activeFocusOnTab: true
    currentIndex: -1
    boundsBehavior: Flickable.StopAtBounds
    Accessible.role: Accessible.List
    Accessible.name: qsTr("Lyrics")
    delegate: immersive ? scenic : plain
    Component {
        id: scenic
        ImmersiveLine { list: lines }
    }
    Component {
        id: plain
        PanelLine { list: lines }
    }
    onMovementStarted: {
        scroller.stop();
        follow = false;
    }
    onVisibleChanged: if (visible)
        Qt.callLater(recenter)
    onWidthChanged: Qt.callLater(recenter)
    onHeightChanged: Qt.callLater(recenter)
    HoverHandler { id: overLines }
    Keys.onUpPressed: moveCursor(-1)
    Keys.onDownPressed: moveCursor(1)
    Keys.onReturnPressed: seekCursor()
    Keys.onEnterPressed: seekCursor()
    NumberAnimation {
        id: scroller
        target: lines
        property: "contentY"
        duration: T.slow * 2
        easing.type: T.curve
    }
    Connections {
        target: lyrics
        function onProgressed() {
            if (lines.visible && lines.follow && lines.synced)
                lines.reveal(lyrics.current, true);
        }
        function onChanged() {
            lines.follow = true;
            lines.cursor = -1;
            scroller.stop();
            lines.positionViewAtBeginning();
            Qt.callLater(lines.recenter);
        }
    }
}
