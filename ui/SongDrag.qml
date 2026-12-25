import QtQuick

// Takes songs from the open list to a playlist of the left column: the one under the pointer, or all
// the picked ones when it is one of them. Nothing changes before the pointer lets go.
Item {
    id: drag
    objectName: "songDrag"
    // The page that shows the songs.
    required property Item page
    // The left column, and the list of playlists in it.
    required property Item column
    required property ListView playlists
    // The song under the pointer. Its row tells.
    property SongRow over: null
    // It has somewhere to go.
    readonly property bool ready: !!over && T.showSidebar && playlists.count > 0 && n.playlists.canAdd(over.entry)
    // The button is down on a song, which may become a drag.
    property bool pressed: false
    property bool dragging: false
    property var song: ({})
    // The song is picked, so all the others come with it.
    property bool together: false
    property var pictures: []
    property string label: ""
    // The playlist under the pointer, and the same one if it takes the songs.
    property var aimed: null
    readonly property var target: aimed && n.playlists.rights(aimed.key).tracks && !refused(aimed) ? aimed : null

    // It is known not to take them, or they come from there.
    function refused(playlist) {
        const rights = n.playlists.rights(playlist.key);
        return rights.known && !rights.tracks || playlist.key === song.playlist;
    }
    function hover(row, hovered) {
        if (hovered)
            over = row;
        else if (over === row)
            over = null;
    }
    function begin() {
        together = n.picks.has(song) && n.picks.count !== 1;
        pictures = together ? selection.songs(2) : [song];
        label = together ? n.picks.label : T.named(song);
        dragging = true;
        n.mover = drag;
        follow();
    }
    function follow() {
        const at = handler.centroid.scenePosition;
        // Below the pointer, so that the playlist under it stays readable.
        card.x = Math.max(T.gap, Math.min(at.x + 16, width - card.width - T.gap));
        card.y = Math.max(T.gap, Math.min(at.y + 20, height - card.height - T.gap));
        aim();
    }
    function aim() {
        if (!dragging)
            return;
        const point = handler.centroid.scenePosition;
        const at = playlists.mapFromItem(null, point);
        // A row reaches from one side of the column to the other.
        const beside = column.contains(column.mapFromItem(null, point));
        const inside = beside && at.y >= 0 && at.y < playlists.height;
        const found = inside ? playlists.itemAt(1, at.y + playlists.contentY)?.modelData ?? null : null;
        if (found && found.key !== aimed?.key && !n.playlists.rights(found.key).known)
            n.resolveMediaDetails(found);
        aimed = found;
        const edge = Math.min(T.track, playlists.height / 4);
        roll.speed = !beside ? 0 : Math.max(-1, Math.min(0, at.y / edge - 1))
            + Math.min(1, Math.max(0, 1 - (playlists.height - at.y) / edge));
    }
    function drop() {
        if (!dragging)
            return;
        const playlist = target;
        end();
        if (!playlist)
            return;
        if (together)
            n.picks.addTo(playlist);
        else
            n.playlists.add(playlist, [song]);
    }
    function cancel() {
        if (!dragging)
            return;
        end();
        // The button may still be down.
        handler.enabled = false;
        Qt.callLater(() => handler.enabled = true);
    }
    function end() {
        dragging = false;
        aimed = null;
        n.mover = null;
    }
    onVisibleChanged: if (!visible)
        cancel()

    // Behind the page, so that the rows still get their clicks.
    Item {
        parent: stage
        anchors.fill: parent
        z: -1
        containmentMask: QtObject {
            function contains(point: point): bool {
                return drag.ready || drag.pressed || drag.dragging;
            }
        }
        DragHandler {
            id: handler
            objectName: "songDragHandler"
            target: null
            // Fingers on a touch screen scroll the page.
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
            grabPermissions: PointerHandler.CanTakeOverFromAnything
            onActiveChanged: if (active)
                drag.begin()
            onCentroidChanged: if (active) // A release resets it first.
                drag.follow()
            onGrabChanged: transition => {
                if (transition === PointerDevice.GrabPassive && drag.over)
                    drag.song = drag.over.entry;
                drag.pressed = transition === PointerDevice.GrabPassive || transition === PointerDevice.GrabExclusive;
                if (transition === PointerDevice.UngrabExclusive)
                    drag.drop();
            }
            onCanceled: drag.cancel()
        }
    }
    // The page keeps still from the press on. A quick hand passes both drag thresholds in one event.
    Binding {
        target: drag.page
        property: "interactive"
        value: false
        when: drag.pressed || drag.dragging
    }
    // Nothing below answers to the pointer meanwhile.
    HoverHandler {
        enabled: drag.dragging
        blocking: true
        cursorShape: Qt.ClosedHandCursor
    }
    Shortcut {
        sequence: "Escape"
        enabled: drag.dragging
        onActivated: drag.cancel()
    }
    // Near an end of the playlists, the ones beyond it come.
    FrameAnimation {
        id: roll
        property real speed: 0
        running: drag.dragging && speed !== 0
        onTriggered: {
            const view = drag.playlists, end = Math.max(0, view.contentHeight - view.height);
            const wanted = view.contentY + speed * 480 * Math.min(frameTime, 0.05);
            view.contentY = Math.max(view.originY, Math.min(view.originY + end, wanted));
        }
    }
    Connections {
        target: drag.playlists
        enabled: drag.dragging
        function onContentYChanged() {
            drag.aim();
        }
    }
    Connections {
        target: n
        function onNavigated() {
            drag.cancel();
        }
    }
    Connections {
        target: selection
        function onChanged() {
            if (!drag.dragging || !drag.together)
                return;
            if (n.picks.any)
                drag.label = n.picks.label;
            else
                drag.cancel();
        }
    }

    Rectangle {
        id: card
        objectName: "draggedSongs"
        width: face.width + words.width + 28
        height: face.height + 14
        visible: opacity > 0
        opacity: drag.dragging ? 1 : 0
        radius: T.radius
        color: T.surface
        border.width: T.border
        border.color: T.hair
        Behavior on opacity {
            enabled: T.fast > 0
            NumberAnimation {
                duration: T.fast
                easing.type: T.curve
            }
        }
        SongPile {
            id: face
            x: 7
            y: 7
            size: 36
            songs: drag.pictures
        }
        Column {
            id: words
            x: face.x + face.width + 10
            anchors.verticalCenter: parent.verticalCenter
            LabelText {
                objectName: "draggedLabel"
                width: Math.min(implicitWidth, 220)
                text: drag.label
                font.weight: T.semibold
            }
            LabelText {
                width: Math.min(implicitWidth, 220)
                visible: !drag.together && !!text
                text: drag.song.artist ?? ""
                color: T.dim
                font.pixelSize: T.small
            }
        }
    }
}
