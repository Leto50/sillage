import QtQuick
import QtQuick.Controls

Menu {
    id: menu
    objectName: "mediaMenu"
    required property Item windowContent
    parent: windowContent
    modal: true
    // Keep Qt's modal input layer transparent.
    Overlay.modal: Item {}
    property var item: ({})
    property bool playInDetail: false
    readonly property var details: n.withMediaDetails(item)
    readonly property var favorite: n.preference(item, false)
    readonly property var dislike: n.preference(item, true)

    readonly property var playlistRights: item.kind === "playlist" ? n.playlists.rights(item.key) : n.playlists.none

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
        n.resolveMediaDetails(entry);
        let point = anchor.mapToItem(windowContent, position ?? Qt.point(0, anchor.height));
        if (!position && windowContent.height - point.y < implicitHeight) {
            const above = anchor.mapToItem(windowContent, Qt.point(0, -implicitHeight));
            const beside = anchor.mapToItem(windowContent, Qt.point(-implicitWidth, 0));
            if (above.y >= 0)
                point = above;
            else if (beside.x >= margins)
                // Never over the button: a second click there must only close the menu.
                point = beside;
        }
        // Open on the other side of the pointer near the right edge. Otherwise Qt shifts the menu
        // under it, and releasing the right button triggers the entry found there.
        if (position && point.x + implicitWidth > windowContent.width - margins && point.x - implicitWidth >= margins)
            point.x -= implicitWidth;
        popup(point);

        // Qt starts popup(position) with no current item. Select one so that
        // immediate keyboard activation works from both opening gestures.
        for (let index = 0; index < count; ++index) {
            const choice = itemAt(index);
            if (choice?.enabled && choice.visible) {
                currentIndex = index;
                break;
            }
        }
    }
    margins: T.gap
    padding: T.gap
    implicitWidth: Math.max(T.railWidth + T.margin, implicitContentWidth + 2 * padding)
    background: Rectangle {
        color: T.surface
        radius: T.immersive ? T.radius : T.popupRadius
        border.color: T.line
        border.width: T.border
    }
    component Choice: MenuItem {
        id: choice
        HoverHandler {
            enabled: choice.enabled
            cursorShape: Qt.PointingHandCursor
        }
        implicitHeight: T.row
        horizontalPadding: T.pad
        contentItem: LabelText {
            text: choice.text
            textFormat: Text.PlainText
            color: choice.enabled ? T.text : Qt.alpha(T.text, T.muted)
        }
        background: Rectangle {
            radius: T.radius
            color: choice.enabled && (choice.highlighted || choice.down) ? T.hover : "transparent"
            border.width: choice.visualFocus ? T.border : 0
            border.color: T.focusRing
        }
    }
    Choice {
        text: qsTr("Play now")
        enabled: n.canPlay && menu.item.playable !== false
        onTriggered: menu.item.id ? n.playQueued(menu.item) : n.play(menu.item, false, menu.playInDetail)
    }
    Choice {
        text: qsTr("Play next")
        enabled: n.canQueueItem(menu.item)
        onTriggered: n.enqueue(menu.item, true)
    }
    Choice {
        text: qsTr("Add to queue")
        enabled: n.canQueueItem(menu.item)
        onTriggered: n.enqueue(menu.item)
    }
    Choice {
        objectName: "addToPlaylistChoice"
        text: qsTr("Add to playlist…")
        visible: n.playlists.canAdd(menu.item)
        height: visible ? implicitHeight : 0
        enabled: visible
        onTriggered: playlistDialogs.choose([menu.details])
    }
    Choice {
        objectName: "removeFromPlaylistChoice"
        text: qsTr("Remove from playlist")
        visible: !!menu.item.entry && n.playlists.rights(menu.item.playlist).tracks
        height: visible ? implicitHeight : 0
        enabled: visible && n.playlists.canRemove(menu.item)
        onTriggered: n.playlists.remove(menu.item)
    }
    Choice {
        objectName: "renamePlaylistChoice"
        text: qsTr("Rename playlist…")
        visible: menu.playlistRights.rename
        height: visible ? implicitHeight : 0
        enabled: visible
        onTriggered: playlistDialogs.rename(menu.item)
    }
    Choice {
        objectName: "deletePlaylistChoice"
        text: qsTr("Delete playlist…")
        visible: menu.playlistRights.erase
        height: visible ? implicitHeight : 0
        enabled: visible
        onTriggered: playlistDialogs.erase(menu.item)
    }
    Choice {
        objectName: "favoriteChoice"
        text: menu.favorite === undefined ? qsTr("Favorites")
            : menu.favorite ? qsTr("Remove from favorites") : qsTr("Add to favorites")
        enabled: menu.favorite !== undefined && n.canSetPreference(menu.item, false)
        onTriggered: n.setPreference(menu.item, false, !menu.favorite)
    }
    Choice {
        text: menu.dislike === true ? qsTr("Undo dislike") : qsTr("Dislike")
        enabled: menu.dislike !== undefined && n.canSetPreference(menu.item, true)
        onTriggered: n.setPreference(menu.item, true, !menu.dislike)
    }
    component Step: Choice {
        required property int steps
        visible: n.canMove(menu.item)
        height: visible ? implicitHeight : 0
        enabled: visible && !!n.upcomingNear(menu.item, steps)
        onTriggered: n.stepUpcoming(menu.item, steps)
    }
    Step {
        objectName: "moveUpChoice"
        text: qsTr("Move up")
        steps: -1
    }
    Step {
        objectName: "moveDownChoice"
        text: qsTr("Move down")
        steps: 1
    }
    Choice {
        objectName: "removeChoice"
        text: qsTr("Remove from queue")
        visible: !!menu.item.id
        height: visible ? implicitHeight : 0
        enabled: visible && n.canRemove(menu.item)
        onTriggered: n.removeUpcoming(menu.item)
    }
    Choice {
        objectName: "goToSongChoice"
        text: qsTr("Go to song")
        visible: n.canShowTrack && menu.item.kind === "track"
            && !(n.page === "track" && n.detail.key === menu.item.key)
        height: visible ? implicitHeight : 0
        enabled: visible
        onTriggered: n.showTrack(menu.details)
    }
    Choice {
        text: qsTr("Go to album")
        visible: n.canBrowse && !!menu.details.album?.key
        height: visible ? implicitHeight : 0
        enabled: visible
        onTriggered: n.openLink(menu.details.album, menu.details)
    }
    Instantiator {
        model: n.canBrowse ? (menu.details.artists || []).filter(artist => artist.key) : []
        delegate: Choice {
            required property var modelData
            text: qsTr("Go to %1").arg(modelData.title)
            onTriggered: n.open(modelData)
        }
        onObjectAdded: (index, object) => menu.addItem(object)
        onObjectRemoved: (index, object) => menu.removeItem(object)
    }
    enter: Transition {
        enabled: T.fast > 0
        NumberAnimation {
            property: "opacity"
            from: 0
            to: 1
            duration: T.fast
            easing.type: T.curve
        }
    }
    exit: Transition {
        enabled: T.fast > 0
        NumberAnimation {
            property: "opacity"
            from: 1
            to: 0
            duration: T.fast
            easing.type: T.curve
        }
    }
}
