import Sillage 1.0
import QtQuick
import QtQuick.Layouts

// Lyrics for the right panel. Loading and timing come from the shared `lyrics` engine.
ColumnLayout {
    id: panel
    objectName: "lyricsPanel"
    spacing: T.gap
    readonly property bool synced: lyrics.status === Lyrics.Synced
    readonly property bool readable: synced || lyrics.status === Lyrics.Plain
    // Follow the sung line until the reader scrolls or moves the keyboard cursor.
    property bool follow: true
    property int cursor: -1
    readonly property int step: 250

    function message() {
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
            return qsTr("Lyrics appear here when a track is playing.");
        }
    }
    function offsetText() {
        const seconds = (Math.abs(lyrics.offset) / 1000).toFixed(2);
        return lyrics.offset === 0 ? qsTr("On time")
            : lyrics.offset > 0 ? qsTr("%1 s later").arg(seconds) : qsTr("%1 s earlier").arg(seconds);
    }
    function reveal(index, animate) {
        if (index < 0 || index >= list.count || !list.visible)
            return;
        scroller.stop();
        const from = list.contentY;
        list.positionViewAtIndex(index, ListView.Center);
        if (!animate || T.slow === 0 || !T.fullMotion)
            return;
        const to = list.contentY;
        list.contentY = from;
        scroller.to = to;
        scroller.restart();
    }
    function resume() {
        follow = true;
        cursor = -1;
        reveal(lyrics.current, true);
    }
    function moveCursor(delta) {
        if (!list.count)
            return;
        const start = cursor >= 0 ? cursor : Math.max(lyrics.current, 0) - (delta > 0 ? 1 : -1);
        cursor = Math.max(0, Math.min(list.count - 1, start + delta));
        follow = false;
        scroller.stop();
        list.positionViewAtIndex(cursor, ListView.Contain);
    }

    Connections {
        target: lyrics
        function onProgressed() {
            if (panel.follow && panel.synced)
                panel.reveal(lyrics.current, true);
        }
        function onChanged() {
            panel.follow = true;
            panel.cursor = -1;
            scroller.stop();
            list.positionViewAtBeginning();
            Qt.callLater(() => panel.reveal(lyrics.current, false));
        }
    }

    LabelText {
        Layout.fillWidth: true
        visible: !!n.now.title
        text: [n.now.title, n.now.artist].filter(Boolean).join(" · ")
        textFormat: Text.PlainText
        color: T.dim
        font.pixelSize: T.small
    }
    RowLayout {
        objectName: "lyricsTiming"
        visible: panel.synced && !n.demo
        Layout.fillWidth: true
        spacing: 0
        LabelText {
            Layout.fillWidth: true
            text: panel.offsetText()
            color: lyrics.offset === 0 ? T.dim : T.text
            font.pixelSize: T.small
        }
        ActionButton {
            objectName: "lyricsEarlier"
            glyph: "minus"
            hint: qsTr("Show lyrics earlier")
            enabled: lyrics.offset > -10000
            onClicked: lyrics.offset -= panel.step
        }
        ActionButton {
            objectName: "lyricsLater"
            glyph: "plus"
            hint: qsTr("Show lyrics later")
            enabled: lyrics.offset < 10000
            onClicked: lyrics.offset += panel.step
        }
        ActionButton {
            objectName: "lyricsResetTiming"
            glyph: "rotate-ccw"
            hint: qsTr("Reset lyrics timing")
            enabled: lyrics.offset !== 0
            onClicked: lyrics.offset = 0
        }
    }
    LabelText {
        Layout.fillWidth: true
        visible: lyrics.status === Lyrics.Plain
        text: lyrics.timingRejected
            ? qsTr("The source timing does not match this recording, so these lyrics are not synchronized.")
            : qsTr("These lyrics are not synchronized.")
        wrapMode: Text.Wrap
        color: T.dim
        font.pixelSize: T.small
    }
    ColumnLayout {
        objectName: "lyricsState"
        visible: !panel.readable
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: T.gap
        Item { Layout.fillHeight: true }
        LabelText {
            Layout.fillWidth: true
            text: panel.message()
            wrapMode: Text.Wrap
            horizontalAlignment: Text.AlignHCenter
            color: T.dim
        }
        ActionButton {
            objectName: "lyricsRetry"
            Layout.alignment: Qt.AlignHCenter
            visible: lyrics.status === Lyrics.Failed || lyrics.status === Lyrics.Unavailable
            pill: true
            text: qsTr("Try again")
            onClicked: lyrics.retry()
        }
        Item { Layout.fillHeight: true }
    }
    ListView {
        id: list
        objectName: "lyricsList"
        visible: panel.readable
        Layout.fillWidth: true
        Layout.fillHeight: true
        // Lines keep the panel width. The sung one grows into this margin instead of being cut.
        Layout.rightMargin: -T.gap
        clip: true
        // Native glyphs snap to whole pixels, so rows must sit on them to scroll together.
        spacing: Math.round(T.gap / 2)
        model: lyrics.lines
        activeFocusOnTab: true
        boundsBehavior: Flickable.StopAtBounds
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Lyrics")
        onMovementStarted: {
            scroller.stop();
            panel.follow = false;
        }
        onWidthChanged: if (panel.follow && panel.synced)
            Qt.callLater(() => panel.reveal(lyrics.current, false))
        Keys.onUpPressed: panel.moveCursor(-1)
        Keys.onDownPressed: panel.moveCursor(1)
        Keys.onReturnPressed: lyrics.seekTo(panel.cursor)
        Keys.onEnterPressed: lyrics.seekTo(panel.cursor)
        NumberAnimation {
            id: scroller
            target: list
            property: "contentY"
            duration: T.slow * 2
            easing.type: T.curve
        }
        delegate: LyricLine {
            width: ListView.view.width - T.gap
            sung: panel.synced && lyrics.current >= 0 && index >= lyrics.current && index <= lyrics.currentLast
            past: panel.synced && lyrics.current >= 0 && index < lyrics.current
            dimmed: panel.synced
            seekable: lyrics.canSeek
            focused: list.activeFocus && panel.cursor === index
            onSeek: {
                panel.cursor = -1;
                panel.follow = true;
                lyrics.seekTo(index);
            }
        }
    }
    ActionButton {
        objectName: "lyricsFollow"
        visible: panel.synced && !panel.follow && lyrics.current >= 0
        Layout.alignment: Qt.AlignHCenter
        pill: true
        glyph: "locate-fixed"
        text: qsTr("Back to current line")
        onClicked: panel.resume()
    }
    LabelText {
        Layout.fillWidth: true
        visible: panel.readable && !!lyrics.source
        text: lyrics.language ? qsTr("Source: %1 · %2").arg(lyrics.source).arg(lyrics.language)
            : qsTr("Source: %1").arg(lyrics.source)
        textFormat: Text.PlainText
        color: T.dim
        font.pixelSize: T.small
    }
}
