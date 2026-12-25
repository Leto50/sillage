import Sillage 1.0
import QtQuick

// The song that plays, above what the right panel lists. Its cover pauses it, and its title leads to
// its page.
Item {
    id: song
    objectName: "panelSong"
    // Also tells the tempo and the key.
    property bool analysed: false
    readonly property int size: 43
    readonly property bool revealed: hover.hovered || context.focusWithin
    readonly property var details: n.withMediaDetails(n.now)

    implicitHeight: Math.max(size, words.height)
    Keys.forwardTo: [context]
    HoverHandler { id: hover }
    MediaContext {
        id: context
        entry: n.now
    }

    Cover {
        id: cover
        width: song.size
        corner: 8
        art: n.now.art || ""
        ActionButton {
            objectName: "panelToggle"
            anchors.fill: parent
            visible: n.canPlay
            // Tab reaches it, too, and then it shows.
            opacity: song.revealed ? 1 : 0
            glyph: n.toggleGlyph
            size: 17
            hint: n.toggleHint
            tint: "white"
            background: Rectangle {
                radius: cover.radius
                color: Qt.rgba(0, 0, 0, 0.52)
                border.width: parent.visualFocus ? T.border : 0
                border.color: "white"
            }
            onClicked: n.cmd(Source.Toggle)
        }
    }
    Column {
        id: words
        anchors.left: cover.right
        anchors.leftMargin: 11
        anchors.right: overflow.visible ? overflow.left : parent.right
        // Two lines stand beside the middle of the cover.
        topPadding: 1
        SongTitle {
            objectName: "panelTitle"
            width: Math.min(implicitWidth, parent.width)
            height: 22
            font.pixelSize: 15
            font.letterSpacing: -0.2
        }
        MediaCredits {
            width: parent.width
            height: 19
            entry: song.details
            fallback: T.kind(n.now.kind)
        }
        MusicalFacts {
            width: parent.width
            visible: song.analysed && !!summary
        }
    }
    ActionButton {
        id: overflow
        objectName: "mediaOverflow"
        property bool mediaTarget: true
        anchors.right: parent.right
        // In the column of the menus below.
        anchors.rightMargin: -(width - size) / 2
        y: (song.size - height) / 2
        width: 34
        height: width
        visible: mediaMenu.available(n.now) && (song.revealed || activeFocus)
        glyph: "ellipsis"
        size: 17
        hint: qsTr("Media actions")
        onClicked: mediaMenu.showFor(n.now, overflow)
    }
}
