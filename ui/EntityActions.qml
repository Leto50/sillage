import QtQuick

// The buttons under the name of an album, a playlist, an artist or a song.
Row {
    id: actions
    property QtObject colors: T
    required property var entry
    // There is something to play.
    property bool ready: true
    property bool canShuffle: n.canShuffle
    default property alias more: extras.data
    readonly property int side: T.tight ? 33 : 39
    spacing: T.tight ? 7 : 10
    signal play(bool shuffle)

    ActionButton {
        objectName: "playEntity"
        colors: actions.colors
        height: actions.side
        primary: true
        pill: true
        visible: n.canPlay
        enabled: actions.ready
        glyph: "play"
        text: "Lecture"
        onClicked: actions.play(false)
    }
    ActionButton {
        objectName: "shuffleEntity"
        readonly property bool roomy: actions.width >= 320
        colors: actions.colors
        width: roomy ? implicitWidth : height
        height: actions.side
        pill: true
        visible: actions.canShuffle
        enabled: actions.ready
        glyph: "shuffle"
        text: roomy ? "Aléatoire" : ""
        hint: roomy ? "" : qsTr("Shuffle")
        onClicked: actions.play(true)
    }
    Row {
        id: extras
        spacing: actions.spacing
    }
    GlassButton {
        id: menu
        objectName: "mediaOverflow"
        property bool mediaTarget: true
        colors: actions.colors
        width: height
        height: actions.side
        fill: "transparent"
        visible: mediaMenu.available(actions.entry)
        focusPolicy: Qt.TabFocus
        glyph: "ellipsis"
        hint: qsTr("Media actions")
        onClicked: mediaMenu.showFor(actions.entry, menu)
    }
}
