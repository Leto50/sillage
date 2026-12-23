import QtQuick

// A line of the lyrics and how it answers: a click on it plays the song from there. The panel and
// the fullscreen scene each draw their own words on it.
Item {
    id: line
    required property var modelData
    required property int index
    // The LyricsList that holds the line.
    required property Item list
    readonly property bool sung: list.synced && lyrics.current >= 0
        && index >= lyrics.current && index <= lyrics.currentLast
    readonly property bool past: list.synced && lyrics.current >= 0 && index < lyrics.current
    readonly property bool focused: list.activeFocus && list.cursor === index
    readonly property bool canSeek: lyrics.canSeek && modelData.start >= 0
    readonly property bool lit: hover.hovered && canSeek && list.pointing
    // A blank line between two stanzas of plain lyrics.
    readonly property bool blank: !modelData.text && !modelData.gap
    readonly property string words: modelData.gap ? "• • •" : modelData.text
    width: list.width

    function seek() {
        list.cursor = -1;
        list.follow = true;
        lyrics.seekTo(index);
    }
    Accessible.role: canSeek ? Accessible.Button : Accessible.StaticText
    Accessible.name: modelData.gap ? qsTr("Instrumental") : modelData.text
    Accessible.description: canSeek ? qsTr("Play from this line") : ""
    Accessible.onPressAction: if (canSeek) seek()
    HoverHandler {
        id: hover
        enabled: line.canSeek
        cursorShape: line.list.pointing ? Qt.PointingHandCursor : Qt.BlankCursor
    }
    TapHandler {
        enabled: line.canSeek
        onTapped: line.seek()
    }
}
