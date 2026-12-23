import QtQuick

// The buttons under the name of an album, a playlist, an artist or a song.
Row {
    id: actions
    property QtObject colors: T
    required property var entry
    // There is something to play.
    property bool ready: true
    property bool canShuffle: n.canShuffle
    // It plays now, so the main button pauses it.
    property bool playing: false
    // The button of the menu is there.
    property bool menu: true
    // The buttons lie on a wide photo. They are larger there, and made of clear glass.
    property bool onPhoto: false
    default property alias more: extras.data
    readonly property int side: onPhoto ? (T.tight ? 35 : 44) : T.tight ? 33 : 39
    readonly property int inset: onPhoto ? (T.tight ? 15 : 21) : T.tight ? 13 : T.pad
    readonly property int fontSize: T.body + (onPhoto ? (T.tight ? 0 : 1) : T.tight ? -1 : 0)
    // Only the main button keeps its name when there is less room than this.
    readonly property bool roomy: width >= 320
    spacing: T.tight ? 7 : 10
    signal play(bool shuffle)

    ActionButton {
        objectName: "playEntity"
        colors: actions.colors
        width: implicitContentWidth + 2 * actions.inset
        height: actions.side
        primary: true
        pill: true
        visible: n.canPlay
        enabled: actions.ready
        glyph: actions.playing ? n.toggleGlyph : "play"
        text: !actions.playing ? "Lecture" : n.canPause ? qsTr("Pause") : qsTr("Stop")
        font.pixelSize: actions.fontSize
        onClicked: actions.play(false)
    }
    PaneButton {
        objectName: "shuffleEntity"
        colors: actions.colors
        clear: actions.onPhoto
        width: actions.roomy ? implicitContentWidth + 2 * actions.inset : height
        height: actions.side
        visible: actions.canShuffle
        enabled: actions.ready
        glyph: "shuffle"
        text: actions.roomy ? "Aléatoire" : ""
        hint: actions.roomy ? "" : qsTr("Shuffle")
        font.pixelSize: actions.fontSize
        onClicked: actions.play(true)
    }
    Row {
        id: extras
        spacing: actions.spacing
    }
    PaneButton {
        id: overflow
        objectName: "mediaOverflow"
        property bool mediaTarget: true
        colors: actions.colors
        clear: actions.onPhoto
        bare: true
        width: height
        height: actions.side
        visible: actions.menu && mediaMenu.available(actions.entry)
        focusPolicy: Qt.TabFocus
        glyph: "ellipsis"
        hint: qsTr("Media actions")
        onClicked: mediaMenu.showFor(actions.entry, overflow)
    }
}
