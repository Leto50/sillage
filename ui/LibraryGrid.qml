import QtQuick
import QtQuick.Controls

// A page of albums, artists or playlists. The covers light the page around them.
GridView {
    id: grid
    objectName: "libraryGrid"
    property QtObject colors: T
    function capturePosition() {
        return {offset: contentY - originY};
    }
    function focusSearchResults() {
        if (!count || n.list.query && !n.list.found)
            return;
        positionViewAtIndex(0, GridView.Contain);
        itemAtIndex(0).card.forceActiveFocus(Qt.TabFocusReason);
    }
    // The arrows of the window keep their outline. The view would give the focus to a current cover without one.
    keyNavigationEnabled: false
    currentIndex: -1
    function restorePosition(position) {
        forceLayout();
        cancelFlick();
        contentY = originY + position.offset;
        returnToBounds();
    }
    // The first cover found goes under the toolbar, unless the top of the page is there already.
    function showResults() {
        cancelFlick();
        forceLayout();
        contentY = Math.min(contentY, originY + Math.max(0, (headerItem?.height ?? 0) - T.pageTop - T.pad));
    }
    leftMargin: T.margin
    // Each cell ends with the space before the next one. The last one needs room for it too, and a
    // pixel for rounding, or the view shows one column less.
    rightMargin: T.margin - T.cardSpacing - 1
    // A few covers leave the page as high as before, so that nothing moves from one letter to the next.
    bottomMargin: !n.list.query ? T.pageBottom
        : Math.max(T.pageBottom, height - T.pageTop - T.pad - Math.ceil(held / Math.max(1, Math.floor((width - leftMargin - rightMargin) / cellWidth))) * cellHeight)
    readonly property string kind: n.page === "search" ? n.category
        : n.page === "artists" ? "artist" : n.page === "playlists" ? "playlist" : "album"
    // All albums, shorter releases or compilations of one artist.
    readonly property bool releases: !!n.releases[n.part]
    readonly property real inner: width - 2 * T.margin
    // From the margins, so that the view counts its columns again when only those change.
    cellWidth: (width - leftMargin - rightMargin - 1) / (kind === "playlist" ? T.bands(inner) : T.wall(inner))
    readonly property real side: cellWidth - T.cardSpacing
    cellHeight: kind === "playlist" ? T.bandHeight + T.cardSpacing
        : side + T.wallSpacing + (kind === "artist" ? (T.tight ? 28 : 35)
                                                    : T.cardMargin + T.cardTitleHeight + T.cardCreditHeight)
    model: n.releases[n.part] || catalog
    // The count of the view follows its layout, which the header and the footer take part in.
    readonly property int held: model.count
    clip: true
    // The light of a cell lies outside it, so the cell has to know when it is out of use.
    reuseItems: systemApp.gridPools
    ScrollBar.vertical: ThemeScrollBar {
        colors: grid.colors
        topPadding: T.pageTop
    }
    ThemeScrollAnchor {
        view: grid
        grid: true
        cellHeight: grid.cellHeight
        inset: T.pageTop
    }
    HeaderAnchor { target: grid }
    FocusReveal { view: grid }
    Component.onCompleted: Qt.callLater(positionViewAtBeginning)
    // More covers come before the user reaches the last ones.
    function extend() {
        forceLayout();
        const left = originY + contentHeight - contentY - height;
        if (atYEnd || contentY > originY && left < 2 * height)
            n.fetch();
    }
    onContentYChanged: Qt.callLater(extend)
    onCountChanged: Qt.callLater(extend)
    Connections {
        target: n
        function onNavigated() {
            Qt.callLater(grid.positionViewAtBeginning);
        }
    }
    Connections {
        target: n.list
        function onNarrowed() {
            grid.showResults();
        }
    }
    header: Column {
        width: grid.inner
        topPadding: T.titleTop
        Loader {
            width: parent.width
            sourceComponent: n.page === "search" ? searchHeading : heading
        }
    }
    Component {
        id: searchHeading
        SearchHeader {
            colors: grid.colors
            bottomPadding: T.tight ? 20 : T.shelfSpacing
        }
    }
    Component {
        id: heading
        PageHead {
            colors: grid.colors
            text: n.labels[n.part || n.page] || ""
            tally: grid.releases ? [n.detail.title, n.part === "albums" ? T.albums(grid.model.total) : T.releases(grid.model.total)]
                                   .filter(Boolean).join("  ·  ")
                : grid.kind === "artist" ? T.artists(n.total)
                : grid.kind === "playlist" ? T.playlists(n.total) : T.albums(n.total)
            ActionButton {
                objectName: "createPlaylist"
                // The sidebar has the same button beside its playlists.
                visible: n.page === "playlists" && n.playlists.canCreate && !T.showSidebar
                colors: grid.colors
                pill: true
                glyph: "plus"
                text: qsTr("New playlist")
                onClicked: playlistDialogs.create()
            }
        }
    }
    // The light of a cover would fall on its neighbours if it lay in its own cell.
    Item {
        id: lights
        parent: grid.contentItem
        z: -1
    }
    component Cell: Item {
        id: cell
        required property var modelData
        // Where the keyboard is, for `FocusReveal`.
        required property int index
        property Item card
        property Cover cover
        // The keyboard must not reach a cell that the view keeps for later.
        property bool pooled: false
        enabled: !pooled
        width: grid.cellWidth
        height: grid.cellHeight
        GridView.onPooled: pooled = true
        GridView.onReused: pooled = false
        Halo {
            objectName: "coverLight"
            readonly property bool pale: T.pageLuminance > 0
            parent: lights
            // A cell that the view gives up loses its parent at once, and is deleted later.
            visible: !!cell.cover && !!cell.parent && !cell.pooled
            cover: cell.cover
            x: cell.x - width * 0.0614
            y: cell.y
            width: grid.side * 1.14
            height: width
            radius: width * (grid.kind === "artist" ? 0.5 : 0.26)
            vivid: pale ? 1.3 : 1.35
            light: pale ? 1 : 0.8
            opacity: pale ? cell.card?.pointed ? 0.42 : 0.3 : cell.card?.pointed ? 0.57 : 0.46
            Behavior on opacity {
                enabled: T.slow > 0
                NumberAnimation {
                    duration: T.slow
                    easing.type: T.curve
                }
            }
        }
    }
    delegate: kind === "artist" ? artist : kind === "playlist" ? playlist : album
    Component {
        id: album
        Cell {
            id: slot
            card: record
            cover: record.cover
            AlbumCard {
                id: record
                colors: grid.colors
                shelved: true
                lines: 1
                note: grid.releases ? slot.modelData.year ? String(slot.modelData.year)
                                                          : T.release(slot.modelData.albumType) : ""
                width: grid.side
                height: parent.height - T.wallSpacing
                entry: slot.modelData
                onClicked: n.open(entry)
            }
        }
    }
    Component {
        id: artist
        Cell {
            id: slot
            card: person
            cover: person.cover
            ArtistCard {
                id: person
                colors: grid.colors
                shelved: true
                width: grid.side
                entry: slot.modelData
                onClicked: n.open(entry)
            }
        }
    }
    Component {
        id: playlist
        Cell {
            id: slot
            card: band
            PlaylistCard {
                id: band
                colors: grid.colors
                width: grid.side
                entry: slot.modelData
                onClicked: n.open(entry)
            }
        }
    }
    footer: Loader {
        width: grid.inner
        sourceComponent: n.page === "search" ? ending : waiting
    }
    Component {
        id: ending
        SearchLimit { colors: grid.colors }
    }
    Component {
        id: waiting
        ListEnd {
            colors: grid.colors
            filled: grid.held > 0
            nothing: n.list.query ? qsTr("No results") : "Aucun élément"
        }
    }
}
