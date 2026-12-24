import QtQuick

// The buttons under the name of an album, a playlist, an artist or a song.
Row {
    id: actions
    property QtObject colors: T
    required property var entry
    // How the page shows its list, for a playlist. See `play` in PlayerCommands.
    property var place: null
    // There is something to play.
    property bool ready: true
    property bool canShuffle: n.canShuffle
    // The main button pauses what plays already.
    readonly property bool held: n.isCurrent(entry)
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

    ActionButton {
        id: main
        objectName: "playEntity"
        readonly property bool pauses: actions.held && n.playing
        readonly property var words: ["Lecture", n.canPause ? qsTr("Pause") : qsTr("Stop")]
        // Room for both words, so that its neighbours stay in place.
        Text {
            id: other
            visible: false
            text: main.words[main.pauses ? 0 : 1]
            font: main.font
        }
        colors: actions.colors
        width: Math.max(implicitContentWidth, size + spacing + other.implicitWidth) + 2 * actions.inset
        height: actions.side
        primary: true
        pill: true
        visible: n.canPlay
        enabled: actions.ready
        glyph: actions.held ? n.toggleGlyph : "play"
        text: words[pauses ? 1 : 0]
        font.pixelSize: actions.fontSize
        onClicked: n.toggle(actions.entry, actions.place)
        // The second press of a double click would pause what the first one started.
        onDoubleClicked: {}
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
        onClicked: n.play(actions.entry, true)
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
        glyph: "ellipsis"
        hint: qsTr("Media actions")
        onClicked: mediaMenu.showFor(actions.entry, overflow, null, actions.place)
    }
}
