import QtQuick
import QtQuick.Controls

ListView {
    id: view
    property QtObject colors: T
    objectName: "trackPage"
    readonly property bool searching: n.page === "search"
    // The view does not report a list that is emptied and filled again with as many rows. A search
    // that finds nothing in it leaves it as full as before. A library that opens with its search only
    // has what the search found.
    readonly property bool filled: catalog.total > 0 || catalog.count > 0
    readonly property bool narrowed: !!n.list.query
    readonly property bool searchReady: catalog.count > 0
        && (searching ? !n.loading && !n.searchFailed : n.list.found)
    function focusSearchResults() {
        if (!searchReady)
            return;
        if (currentIndex < 0)
            currentIndex = 0;
        forceActiveFocus();
    }
    readonly property bool mediaTarget: searchReady
    Keys.forwardTo: searchReady && currentItem && Window.window?.activeFocusItem === view
        ? [currentItem] : []
    // Keep the keyboard cursor between the toolbar and the player. The first row also brings back
    // the filters above it.
    highlightRangeMode: searchReady && activeFocus ? ListView.ApplyRange : ListView.NoHighlightRange
    preferredHighlightBegin: T.pageTop
    preferredHighlightEnd: height - T.pageBottom
    onCurrentIndexChanged: if (searching && currentIndex === 0 && highlightRangeMode === ListView.ApplyRange)
        positionViewAtBeginning()
    readonly property bool playlistPage: n.page === "detail" && n.detail.kind === "playlist"
    readonly property bool readOnly: {
        const rights = playlistPage ? n.playlists.rights(n.detail.key) : n.playlists.none;
        return rights.known && !rights.tracks;
    }
    // The page of an album or of a playlist starts with its cover. All songs of an artist do not.
    readonly property var featured: n.part ? ({}) : n.detailHeader()
    function capturePosition() {
        return {offset: contentY - originY, header: headerItem?.height || 0, index: currentIndex, count: count};
    }
    function restorePosition(position) {
        const row = position.playing ? catalog.locate(n.songKeys, n.originPlace) : -1;
        if (row >= 0) {
            show(row, !!position.near);
            return;
        }
        // The song is not in the list, so a new page stays at its top.
        if (position.offset === undefined)
            return;
        settle();
        headerItem?.forceLayout();
        forceLayout();
        cancelFlick();
        currentIndex = position.index >= 0 && position.index < count ? position.index : -1;
        // Past the header, count from the first row: the header may still change height.
        const rows = position.offset - position.header;
        contentY = originY + (rows > 0 ? (headerItem?.height || 0) + rows : position.offset);
        returnToBounds();
    }
    // Brings a song to the middle of what the toolbar and the player leave free. The list of an open page
    // moves there. From far away, only the end of the way shows.
    function show(row, moves) {
        settle();
        cancelFlick();
        headerItem?.forceLayout();
        forceLayout();
        if (activeFocus)
            currentIndex = row;
        const from = contentY;
        positionViewAtIndex(row, ListView.Center);
        contentY = itemAtIndex(row).y - (T.pageTop + height - T.pageBottom - T.song) / 2;
        returnToBounds();
        shown.restart();
        if (!moves || T.slow === 0)
            return;
        landing.to = contentY;
        contentY += Math.max(-height, Math.min(height, from - contentY));
        landing.start();
    }
    // The list goes elsewhere now.
    function settle() {
        landing.stop();
        shown.stop();
    }
    onMovingChanged: settle()
    NumberAnimation {
        id: landing
        target: view
        property: "contentY"
        duration: T.slow * 1.4
        easing.type: T.curve
    }
    // The window gets its size back a little after the fullscreen player has closed, and the song stays in
    // the middle.
    Timer {
        id: shown
        interval: 1000
    }
    onHeightChanged: Qt.callLater(hold)
    function hold() {
        if (shown.running)
            restorePosition({playing: true});
    }
    // The first song found goes under the toolbar, unless the top of the page is there already.
    readonly property real firstRow: (headerItem?.height ?? 0) - T.pageTop - (headerItem?.namesHeight ?? 0)
    function showResults() {
        settle();
        cancelFlick();
        currentIndex = -1;
        headerItem?.forceLayout();
        forceLayout();
        contentY = Math.min(contentY, originY + Math.max(0, firstRow));
    }
    leftMargin: T.margin
    rightMargin: T.margin
    // A few songs leave the page as high as before, so that nothing moves from one letter to the next. The
    // count of the view follows its layout, which this margin takes part in.
    bottomMargin: !narrowed ? T.pageBottom
        : Math.max(T.pageBottom, height - T.pageTop - catalog.count * (T.song + spacing) - T.track)
    property real inner: width - 2 * T.margin
    model: catalog
    clip: true
    reuseItems: true
    ScrollBar.vertical: ThemeScrollBar {
        colors: view.colors
        topPadding: T.pageTop
    }
    ThemeScrollAnchor {
        view: view
        cellHeight: T.song + view.spacing
        inset: T.pageTop
    }
    // A linked credit or a wrapped title can change the height of the list header.
    HeaderAnchor { target: view }
    onModelChanged: Qt.callLater(positionViewAtBeginning)
    Component.onCompleted: Qt.callLater(positionViewAtBeginning)
    Connections {
        target: n
        function onNavigated() {
            view.settle();
            Qt.callLater(view.positionViewAtBeginning);
        }
    }
    Connections {
        target: n.list
        function onNarrowed() {
            view.showResults();
        }
    }
    // More rows come before the user reaches the last one, so that a song near it has some to go on with.
    function extend() {
        forceLayout();
        const row = indexAt(1, contentY + height / 2);
        if (atYEnd || contentY > originY && row >= 0 && count - row < 40)
            n.fetch();
    }
    onContentYChanged: Qt.callLater(extend)
    onCountChanged: Qt.callLater(extend)
    readonly property bool album: n.page === "detail" && n.detail.kind === "album"
    readonly property bool listed: filled && !album
    readonly property SongColumns places: SongColumns {
        width: view.inner
        form: view.album ? SongColumns.Album : SongColumns.Library
        numbered: view.album || view.playlistPage
        hearts: n.hasFavorites
        artist: view.album && view.featured.artist || ""
        uniform: view.album && !!catalog.artist && repeats(catalog.artist)
    }
    header: Column {
        readonly property real namesHeight: names.visible ? names.height : 0
        width: view.inner
        topPadding: view.featured.title ? T.headTop : T.titleTop
        Loader {
            width: parent.width
            active: view.searching
            visible: active
            sourceComponent: SearchHeader {
                colors: view.colors
                bottomPadding: T.tight ? 9 : 14
            }
        }
        Loader {
            width: parent.width
            active: !view.searching && !view.featured.title
            visible: active
            sourceComponent: PageHead {
                colors: view.colors
                text: n.part ? qsTr("Tracks") : n.labels[n.page] || ""
                tally: n.part ? [n.detail.title, T.tracks(catalog.total)].filter(Boolean).join("  ·  ") : T.tracks(n.total)
            }
        }
        Loader {
            width: parent.width
            active: !!view.featured.title
            visible: active
            sourceComponent: EntityHeader {
                colors: view.colors
                entry: view.featured
                facts: FactLine {
                    colors: view.colors
                    links: view.featured.artists || []
                    notes: [view.playlistPage || !(view.featured.artists || []).length ? view.featured.artist : "",
                            view.album && view.featured.year ? String(view.featured.year) : "",
                            T.tracks(catalog.total),
                            view.playlistPage && catalog.duration ? T.length(catalog.duration) : "",
                            view.readOnly ? qsTr("Read-only") : ""]
                }
                actions: EntityActions {
                    colors: view.colors
                    entry: view.featured
                    place: view.playlistPage ? {page: true, list: catalog, row: 0} : null
                    // The source knows what to play before this page does.
                    ready: view.filled || n.loading || n.failed
                }
            }
        }
        Item {
            visible: !!view.featured.title
            width: 1
            height: T.tight ? 18 : 30
        }
        LabelText {
            visible: view.album && view.filled
            height: implicitHeight + (T.tight ? 11 : 12)
            verticalAlignment: Text.AlignTop
            font.pixelSize: T.shelfTitle
            font.bold: true
            font.letterSpacing: -0.65
            color: view.colors.text
            text: qsTr("Tracks")
        }
        SongNames {
            id: names
            width: parent.width
            visible: view.listed
            colors: view.colors
            columns: view.places
        }
    }
    spacing: 2
    delegate: SongRow {
        id: row
        required property var modelData
        required property int index
        colors: view.colors
        columns: view.places
        entry: modelData
        width: view.inner
        number: entry.number || (n.list.plain ? index + 1 : 0)
        banded: index % 2 === 0
        current: n.playsNow(entry.key)
        pickable: true
        // An album or a playlist goes on after the song, and so does any other list. A result of the
        // general search is alone.
        place: view.searching ? null : view.album ? {page: true}
            : {page: view.playlistPage, list: catalog, row: index}
        onClicked: n.open(entry, place)
        Rectangle {
            anchors.fill: parent
            visible: view.searchReady && view.activeFocus && row.ListView.isCurrentItem
            radius: T.radius
            color: "transparent"
            border.color: view.colors.focusRing
            border.width: T.border
        }
    }
    footer: Loader {
        width: view.inner
        sourceComponent: view.searching ? ending : waiting
    }
    Component {
        id: ending
        SearchLimit {
            colors: view.colors
            space: T.pad
        }
    }
    Component {
        id: waiting
        ListEnd {
            height: T.track
            colors: view.colors
            filled: view.count > 0
            nothing: view.narrowed ? qsTr("No results") : "Aucun morceau"
        }
    }
}
