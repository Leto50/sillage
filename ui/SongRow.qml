import QtQuick
import QtQuick.Controls

// One song of a list, on one line. The list gives the columns.
Control {
    id: row
    objectName: "mediaRow"
    property QtObject colors: T
    required property var entry
    required property SongColumns columns
    property int number: 0
    // Every second row is a little lighter.
    property bool banded: false
    property bool current: false
    // Under the title of a brief row: the album, unless the page shows several artists.
    property bool credited: false
    // What follows the song when it plays. See `play` in PlayerCommands.
    property var place: null
    property bool timed: true
    // The song is in the open list, where it can be picked with others.
    property bool pickable: false
    readonly property bool picked: pickable && n.picks.has(entry)
    readonly property bool mediaTarget: true
    readonly property bool isTrack: entry.kind === "track"
    readonly property bool actionable: n.canOpen(entry)
    readonly property bool revealed: hover.hovered || context.focusWithin
    readonly property var details: n.withMediaDetails(entry)
    // Its artist is not the one that the page names already.
    readonly property bool signed: !columns.repeats(entry.artist || "")
    readonly property var favorite: isTrack && n.hasFavorites ? n.preference(entry, false) : undefined
    // Secondary text takes the full ink on the lighter row under the pointer, and on a picked one.
    readonly property color quiet: revealed || picked ? colors.text : colors.dim
    signal clicked
    // A song that plays leaves the selection behind, and the next range starts from it.
    onClicked: if (pickable)
        selection.start(entry)

    // The menu of a picked song is about all of them.
    function showMenu(anchor, position) {
        if (picked && n.picks.count !== 1) {
            selectionMenu.showNear(anchor, position);
            return;
        }
        if (pickable && !picked)
            selection.start(entry);
        mediaMenu.showFor(entry, anchor, position, place);
    }

    implicitHeight: columns.height
    padding: 0
    focusPolicy: actionable || context.enabled ? Qt.TabFocus : Qt.NoFocus
    background: Rectangle {
        radius: T.radius - T.border
        color: row.picked ? (row.revealed ? row.colors.pickedHot : row.colors.picked)
            : row.revealed ? (row.columns.brief ? row.colors.lit : row.colors.hot)
            : row.columns.brief ? "transparent"
            : row.current ? row.colors.lit : row.banded ? row.colors.band : "transparent"
        border.width: row.visualFocus ? T.focusWidth : 0
        border.color: row.colors.focusRing
        Behavior on color {
            enabled: T.fast > 0
            ColorAnimation {
                duration: T.fast
                easing.type: T.curve
            }
        }
    }
    Accessible.role: isTrack ? Accessible.Button : Accessible.Link
    Accessible.name: T.named(entry)
    Accessible.selectable: pickable
    Accessible.selected: picked
    Accessible.onPressAction: if (actionable) row.clicked()
    Keys.onReturnPressed: if (actionable) row.clicked()
    Keys.onEnterPressed: if (actionable) row.clicked()
    Keys.onSpacePressed: event => {
        if (pickable && event.modifiers & (Qt.ControlModifier | Qt.ShiftModifier))
            n.picks.point(entry, event.modifiers);
        else if (actionable)
            row.clicked();
    }
    Keys.forwardTo: [context]
    HoverHandler {
        id: hover
        cursorShape: row.actionable ? Qt.PointingHandCursor : undefined
        onHoveredChanged: if (row.pickable)
            songDrag.hover(row, hovered)
    }
    MouseArea {
        anchors.fill: parent
        enabled: row.actionable
        cursorShape: Qt.PointingHandCursor
        onClicked: row.clicked()
        // The second press of a double click would pause what the first one started.
        onDoubleClicked: {}
    }
    MediaContext {
        id: context
        entry: row.entry
        show: (anchor, position) => row.showMenu(anchor, position)
    }
    // With Ctrl or Shift, a click anywhere on the row picks the song.
    MouseArea {
        anchors.fill: parent
        z: 2
        enabled: row.pickable
        // A mouse area brings its own arrow. Leave the pointer to the links and buttons below.
        cursorShape: undefined
        onPressed: mouse => mouse.accepted = !!(mouse.modifiers & (Qt.ControlModifier | Qt.ShiftModifier))
        onClicked: mouse => n.picks.point(row.entry, mouse.modifiers)
    }

    // Small icons with room around them for the pointer.
    component Shortcut: ActionButton {
        property bool mediaTarget: true
        colors: row.colors
        width: size + 12
        height: width
        anchors.verticalCenter: parent.verticalCenter
    }

    // From three digits on, a number is wider than its column. It goes over both edges, where there
    // is room for it.
    LabelText {
        objectName: "songNumber"
        visible: row.columns.number > 0 && !row.current
        x: row.columns.pad
        width: row.columns.number
        height: parent.height
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideNone
        text: row.number || ""
        color: row.quiet
    }
    Loader {
        active: row.columns.number > 0 && row.current
        x: row.columns.pad + (row.columns.number - width) / 2
        anchors.verticalCenter: parent.verticalCenter
        // At rest it marks the song that plays. Under the pointer it tells what a click does.
        sourceComponent: Glyph {
            size: 15
            glyph: row.revealed ? n.toggleGlyph : "audio-lines"
            color: row.colors.mark
            opacity: n.playing || row.revealed ? 1 : 0.55
        }
    }
    Loader {
        active: row.columns.cover > 0
        x: row.columns.coverX
        anchors.verticalCenter: parent.verticalCenter
        sourceComponent: Item {
            width: row.columns.cover
            height: width
            Cover {
                width: parent.width
                corner: 7
                art: row.entry.art || ""
                outline: Qt.rgba(1, 1, 1, 0.13)
            }
            Loader {
                anchors.fill: parent
                active: row.revealed && row.actionable && row.isTrack
                sourceComponent: ActionButton {
                    objectName: "trackPlayShortcut"
                    property bool mediaTarget: true
                    glyph: row.current ? n.toggleGlyph : "play"
                    size: 16
                    hint: row.current ? n.toggleHint : qsTr("Play track")
                    tint: "white"
                    background: Rectangle {
                        radius: Math.min(7, width / 6)
                        color: Qt.rgba(0, 0, 0, 0.47)
                        border.width: parent.visualFocus ? T.border : 0
                        border.color: "white"
                    }
                    onClicked: row.clicked()
                    onDoubleClicked: {}
                }
            }
        }
    }
    Column {
        x: row.columns.titleX
        width: row.columns.titleWidth
        anchors.verticalCenter: parent.verticalCenter
        TitleText {
            objectName: "trackTitle"
            width: Math.min(natural, parent.width)
            entry: row.entry
            text: row.entry.title || qsTr("Untitled")
            color: !row.current ? row.colors.text
                : row.picked || row.revealed && !row.columns.brief ? Qt.tint(row.colors.text, Qt.alpha(row.colors.mark, 0.45))
                : row.colors.mark
            quiet: row.quiet
            HoverHandler { id: titleHover }
            ToolTip.visible: (titleHover.hovered || row.activeFocus) && cut()
            ToolTip.text: T.named(row.entry)
            ToolTip.delay: T.tooltipDelay
        }
        Loader {
            width: parent.width
            active: row.columns.stacked && row.signed
            visible: active
            sourceComponent: MediaCredits {
                readonly property bool album: row.columns.brief && !row.credited && !!row.details.album?.title
                colors: row.colors
                tint: row.quiet
                entry: row.details
                fallback: T.kind(row.entry.kind)
                showArtists: !album
                showAlbum: album
                note: album && row.details.year ? String(row.details.year) : ""
                fontSize: T.cardCredit
            }
        }
    }
    Loader {
        x: row.columns.artistX
        width: row.columns.artistWidth
        anchors.verticalCenter: parent.verticalCenter
        active: width > 0 && row.signed
        sourceComponent: MediaCredits {
            colors: row.colors
            tint: row.columns.library ? row.colors.text : row.quiet
            entry: row.details
            fallback: row.isTrack ? "" : T.kind(row.entry.kind)
            fontSize: row.columns.library ? T.body : T.cardCredit
        }
    }
    Loader {
        x: row.columns.albumX
        width: row.columns.albumWidth
        anchors.verticalCenter: parent.verticalCenter
        active: width > 0
        sourceComponent: MediaCredits {
            colors: row.colors
            tint: row.quiet
            entry: row.details
            showArtists: false
            showAlbum: true
            fontSize: T.body
        }
    }
    Loader {
        x: row.columns.heartX - 6
        height: parent.height
        active: row.columns.heart > 0 && row.favorite !== undefined && (row.favorite === true || row.revealed)
        sourceComponent: Item {
            implicitWidth: heart.width
            Shortcut {
                id: heart
                objectName: "favoriteShortcut"
                size: 16
                enabled: n.canSetPreference(row.entry, false)
                opacity: 1
                glyph: row.favorite === true ? "heart-filled" : "heart"
                tint: row.favorite === true ? row.colors.mark : row.colors.text
                hint: row.favorite === true ? qsTr("Remove from favorites") : qsTr("Add to favorites")
                onClicked: n.setPreference(row.entry, false, row.favorite !== true)
            }
        }
    }
    LabelText {
        x: row.columns.timeX
        width: row.columns.time
        height: parent.height
        visible: row.timed
        horizontalAlignment: Text.AlignRight
        text: row.entry.duration > 0 ? T.clock(row.entry.duration) : ""
        color: row.quiet
        font.pixelSize: T.cardCredit
    }
    Shortcut {
        id: overflow
        objectName: "mediaOverflow"
        x: row.columns.menuX - 6
        size: row.columns.menu
        visible: mediaMenu.available(row.entry)
        glyph: "ellipsis"
        hint: qsTr("Media actions")
        onClicked: row.showMenu(overflow, null)
    }
}
