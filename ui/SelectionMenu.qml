import QtQuick

// What can be done with all the songs that the user picked.
GlassMenu {
    id: menu
    objectName: "selectionMenu"
    // They stay as they are while the menu closes, even when a choice ends the selection.
    property var songs: []
    property string label: ""
    property int time: 0
    property bool playable: false
    readonly property var first: songs[0] ?? {}

    function showNear(anchor, position = null) {
        songs = selection.songs(2);
        label = n.picks.label;
        time = n.picks.partial ? 0 : selection.duration();
        playable = selection.keys(true).length > 0;
        openNear(anchor, position);
    }
    implicitWidth: 268

    Item {
        objectName: "selectionSubject"
        height: 53
        SongPile {
            id: face
            x: 8
            y: 6
            songs: menu.songs
        }
        Column {
            anchors.left: face.right
            anchors.leftMargin: 11
            anchors.right: parent.right
            anchors.rightMargin: 11
            anchors.verticalCenter: face.verticalCenter
            LabelText {
                objectName: "selectionCount"
                width: parent.width
                text: menu.label
                font.weight: T.semibold
            }
            LabelText {
                width: parent.width
                visible: menu.time > 0
                text: T.length(menu.time)
                color: T.dim
                font.pixelSize: T.small
            }
        }
    }
    MenuLine {}
    MenuChoice {
        objectName: "playPickedChoice"
        glyph: "play"
        text: qsTr("Play now")
        ready: n.canPlay && menu.playable
        onTriggered: n.picks.play()
    }
    MenuChoice {
        objectName: "playPickedNextChoice"
        glyph: "list-start"
        text: qsTr("Play next")
        ready: n.canEnqueue && menu.playable
        onTriggered: n.picks.enqueue(true)
    }
    MenuChoice {
        objectName: "queuePickedChoice"
        glyph: "list-end"
        text: qsTr("Add to queue")
        ready: n.canEnqueue && menu.playable
        onTriggered: n.picks.enqueue()
    }
    MenuLine {}
    MenuChoice {
        objectName: "addPickedChoice"
        glyph: "list-plus"
        text: qsTr("Add to playlist…")
        offered: n.playlists.canAdd(menu.first)
        onTriggered: playlistDialogs.choose()
    }
    MenuChoice {
        objectName: "removePickedChoice"
        glyph: "x"
        text: qsTr("Remove from playlist…")
        offered: !!menu.first.entry && n.playlists.rights(menu.first.playlist).tracks
        ready: n.playlists.canRemove(menu.first)
        onTriggered: playlistDialogs.askRemoval()
    }
    MenuChoice {
        objectName: "clearSelectionChoice"
        glyph: "square-dashed"
        text: qsTr("Clear selection")
        note: "Esc"
        onTriggered: selection.clear()
    }
}
