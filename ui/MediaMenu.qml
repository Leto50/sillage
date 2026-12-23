import QtQuick

// What can be done with a song, an album, an artist or a playlist, under its name.
GlassMenu {
    id: menu
    objectName: "mediaMenu"
    property var item: ({})
    property bool playInDetail: false
    // Opened on the page of the song itself. The menu keeps its lines while it closes.
    property bool onItsPage: false
    readonly property var details: n.withMediaDetails(item)
    readonly property var favorite: n.preference(item, false)
    readonly property var dislike: n.preference(item, true)
    readonly property var playlistRights: item.kind === "playlist" ? n.playlists.rights(item.key) : n.playlists.none
    readonly property var people: n.canBrowse ? (details.artists || []).filter(artist => artist.key) : []

    function available(entry) {
        // Where the entry leads. Opening the entry itself takes a click, not the menu.
        const leads = n.canBrowse && (entry.kind === "track" || !!entry.artists?.some(artist => artist.key));
        const rights = entry.kind === "playlist" ? n.playlists.rights(entry.key) : n.playlists.none;
        return !!entry.key && (n.playlists.canAdd(entry) || n.canPlay || leads || n.canRemove(entry)
            || rights.rename || rights.erase
            || n.canSetPreference(entry, false) || n.canSetPreference(entry, true));
    }
    function showFor(entry, anchor, position = null, inDetail = false) {
        if (!available(entry))
            return;
        item = entry;
        playInDetail = inDetail;
        onItsPage = n.page === "track" && n.detail.key === entry.key;
        n.resolveMediaDetails(entry);
        const tall = fullHeight(), wide = implicitWidth;
        let point = anchor.mapToItem(windowContent, position ?? Qt.point(0, anchor.height));
        if (!position) {
            const button = anchor.mapToItem(windowContent, Qt.rect(0, 0, anchor.width, anchor.height));
            // From the right half of the window, the right ends are aligned.
            if (button.x + button.width / 2 > windowContent.width / 2)
                point.x = button.right - wide;
            if (windowContent.height - margins - point.y < tall) {
                if (button.top - tall >= margins)
                    point.y = button.top - tall;
                else if (button.left - wide >= margins)
                    // Never over the button: a second click there must only close the menu.
                    point = Qt.point(button.left - wide, button.top);
            }
        }
        // Open on the other side of the pointer near the right edge. Otherwise Qt shifts the menu
        // under it, and releasing the right button triggers the entry found there.
        if (position && point.x + wide > windowContent.width - margins && point.x - wide >= margins)
            point.x -= wide;
        openedBy(position ? {hovered: true} : anchor);
        popup(point);

        // Qt starts popup(position) with no current item. Select one so that
        // immediate keyboard activation works from both opening gestures.
        for (let index = 0; index < count; ++index) {
            const choice = itemAt(index);
            if (choice?.activeFocusOnTab) {
                currentIndex = index;
                break;
            }
        }
    }
    implicitWidth: 268

    Item {
        objectName: "menuSubject"
        height: 53
        Portrait {
            id: face
            x: 8
            y: 6
            width: 40
            height: width
            corner: 7
            round: menu.item.kind === "artist"
            name: menu.item.title || ""
            art: menu.item.art || menu.details.art || ""
        }
        Column {
            anchors.left: face.right
            anchors.leftMargin: 11
            anchors.right: parent.right
            anchors.rightMargin: 11
            anchors.verticalCenter: face.verticalCenter
            LabelText {
                width: parent.width
                text: menu.item.title || ""
                textFormat: Text.PlainText
                font.weight: T.semibold
            }
            LabelText {
                width: parent.width
                text: menu.item.artist || menu.details.artist || T.kind(menu.item.kind)
                textFormat: Text.PlainText
                color: T.dim
                font.pixelSize: T.small
            }
        }
    }
    MenuLine {}
    MenuChoice {
        glyph: "play"
        text: qsTr("Play now")
        ready: n.canPlay && menu.item.playable !== false
        onTriggered: menu.item.id ? n.playQueued(menu.item) : n.play(menu.item, false, menu.playInDetail)
    }
    MenuChoice {
        glyph: "list-start"
        text: qsTr("Play next")
        ready: n.canQueueItem(menu.item)
        onTriggered: n.enqueue(menu.item, true)
    }
    MenuChoice {
        glyph: "list-end"
        text: qsTr("Add to queue")
        ready: n.canQueueItem(menu.item)
        onTriggered: n.enqueue(menu.item)
    }
    MenuLine {}
    MenuChoice {
        objectName: "addToPlaylistChoice"
        glyph: "list-plus"
        text: qsTr("Add to playlist…")
        offered: n.playlists.canAdd(menu.item)
        onTriggered: playlistDialogs.choose([menu.details])
    }
    MenuChoice {
        objectName: "removeFromPlaylistChoice"
        glyph: "x"
        text: qsTr("Remove from playlist")
        offered: !!menu.item.entry && n.playlists.rights(menu.item.playlist).tracks
        ready: n.playlists.canRemove(menu.item)
        onTriggered: n.playlists.remove(menu.item)
    }
    MenuChoice {
        objectName: "favoriteChoice"
        glyph: menu.favorite ? "heart-filled" : "heart"
        text: menu.favorite === undefined ? qsTr("Favorites")
            : menu.favorite ? qsTr("Remove from favorites") : qsTr("Add to favorites")
        ready: menu.favorite !== undefined && n.canSetPreference(menu.item, false)
        onTriggered: n.setPreference(menu.item, false, !menu.favorite)
    }
    MenuChoice {
        glyph: "thumbs-down"
        text: menu.dislike === true ? qsTr("Undo dislike") : qsTr("Dislike")
        ready: menu.dislike !== undefined && n.canSetPreference(menu.item, true)
        onTriggered: n.setPreference(menu.item, true, !menu.dislike)
    }
    MenuChoice {
        objectName: "renamePlaylistChoice"
        glyph: "pencil"
        text: qsTr("Rename playlist…")
        offered: menu.playlistRights.rename
        onTriggered: playlistDialogs.rename(menu.item)
    }
    MenuChoice {
        objectName: "deletePlaylistChoice"
        glyph: "trash-2"
        danger: true
        text: qsTr("Delete playlist…")
        offered: menu.playlistRights.erase
        onTriggered: playlistDialogs.erase(menu.item)
    }
    component Step: MenuChoice {
        required property int steps
        offered: n.canMove(menu.item)
        ready: !!n.upcomingNear(menu.item, steps)
        onTriggered: n.stepUpcoming(menu.item, steps)
    }
    MenuLine { offered: up.offered || removal.offered }
    Step {
        id: up
        objectName: "moveUpChoice"
        glyph: "chevron-up"
        text: qsTr("Move up")
        steps: -1
    }
    Step {
        objectName: "moveDownChoice"
        glyph: "chevron-down"
        text: qsTr("Move down")
        steps: 1
    }
    MenuChoice {
        id: removal
        objectName: "removeChoice"
        glyph: "x"
        text: qsTr("Remove from queue")
        offered: !!menu.item.id
        ready: n.canRemove(menu.item)
        onTriggered: n.removeUpcoming(menu.item)
    }
    MenuLine { offered: song.offered || record.offered || menu.people.length > 0 }
    MenuChoice {
        id: song
        objectName: "goToSongChoice"
        glyph: "music-2"
        text: qsTr("Go to song")
        offered: n.canShowTrack && menu.item.kind === "track" && !menu.onItsPage
        onTriggered: n.showTrack(menu.details)
    }
    MenuChoice {
        id: record
        glyph: "disc-3"
        text: qsTr("Go to album")
        offered: n.canBrowse && !!menu.details.album?.key
        onTriggered: n.openLink(menu.details.album, menu.details)
    }
    Instantiator {
        model: menu.people
        delegate: MenuChoice {
            required property var modelData
            glyph: "user-round"
            text: qsTr("Go to %1").arg(modelData.title)
            onTriggered: n.open(modelData)
        }
        onObjectAdded: (index, object) => menu.addItem(object)
        onObjectRemoved: (index, object) => menu.removeItem(object)
    }
}
