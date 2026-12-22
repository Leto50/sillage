import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ListView {
    id: view
    property QtObject colors: T
    objectName: "trackPage"
    readonly property bool searching: n.page === "search"
    // The view does not report a list that is emptied and filled again with as many rows.
    readonly property bool filled: catalog.count > 0
    readonly property bool searchReady: searching && !n.loading && !n.searchFailed && filled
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
    onCurrentIndexChanged: if (currentIndex === 0 && highlightRangeMode === ListView.ApplyRange)
        positionViewAtBeginning()
    readonly property bool playlistPage: n.page === "detail" && n.detail.kind === "playlist"
    readonly property bool readOnly: {
        const rights = playlistPage ? n.playlists.rights(n.detail.key) : n.playlists.none;
        return rights.known && !rights.tracks;
    }
    readonly property bool artistPage: n.page === "detail" && n.detail.kind === "artist"
    property var featured: n.detailHeader()
    function capturePosition() {
        const rail = headerItem?.albumList;
        return {offset: contentY - originY, header: headerItem?.height || 0, index: currentIndex, count: count,
                railOffset: rail ? rail.contentX - rail.originX : 0};
    }
    function restorePosition(position) {
        headerItem?.forceLayout();
        forceLayout();
        cancelFlick();
        currentIndex = position.index >= 0 && position.index < count ? position.index : -1;
        // Past the header, count from the first row: the header may still change height.
        const rows = position.offset - position.header;
        contentY = originY + (rows > 0 ? (headerItem?.height || 0) + rows : position.offset);
        returnToBounds();
        const rail = headerItem?.albumList;
        if (artistPage && rail) {
            rail.forceLayout();
            rail.contentX = rail.originX + position.railOffset;
            rail.returnToBounds();
        }
    }
    leftMargin: T.margin
    rightMargin: T.margin
    bottomMargin: T.pageBottom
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
            Qt.callLater(view.positionViewAtBeginning);
        }
    }
    onAtYEndChanged: if (atYEnd && n.more && !n.loading)
        n.fetch()
    readonly property bool album: n.page === "detail" && n.detail.kind === "album"
    readonly property bool listed: filled && !artistPage && !album
    readonly property SongColumns places: SongColumns {
        width: view.inner
        form: view.album || view.artistPage ? SongColumns.Album : SongColumns.Library
        numbered: view.album || view.artistPage || view.playlistPage
        hearts: n.hasFavorites
    }
    header: Column {
        property alias albumList: rail
        width: view.inner
        topPadding: view.featured.title ? T.headTop : view.searching ? T.pageTop : T.titleTop
        Loader {
            width: parent.width
            active: view.searching
            visible: active
            sourceComponent: SearchHeader {
                bottomPadding: T.pad
            }
        }
        Loader {
            width: parent.width
            active: !view.searching && !view.featured.title
            visible: active
            sourceComponent: PageHead {
                text: n.labels[n.page] || ""
                tally: T.tracks(n.total)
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
                            T.tracks(catalog.count),
                            view.playlistPage && catalog.duration ? T.length(catalog.duration) : "",
                            view.readOnly ? qsTr("Read-only") : ""]
                }
                actions: EntityActions {
                    colors: view.colors
                    entry: view.featured
                    ready: !view.artistPage || view.filled
                    onPlay: shuffle => n.play(view.featured, shuffle)
                }
            }
        }
        Item {
            visible: !!view.featured.title
            width: 1
            height: T.tight ? 18 : 30
        }
        RowLayout {
            visible: rail.visible
            width: parent.width
            LabelText {
                color: view.colors.text
                text: qsTr("Albums")
                font.pixelSize: T.shelfTitle
                font.bold: true
                Layout.fillWidth: true
            }
            PanelButton {
                colors: view.colors
                glyph: "chevron-left"
                enabled: !rail.atXBeginning
                onClicked: rail.advance(-1)
            }
            PanelButton {
                colors: view.colors
                glyph: "chevron-right"
                enabled: !rail.atXEnd
                onClicked: rail.advance(1)
            }
        }
        ListView {
            id: rail
            function advance(direction) {
                if (T.fullMotion)
                    flick(-direction * 1600, 0);
                else
                    contentX = Math.max(originX, Math.min(originX + contentWidth - width,
                                        contentX + direction * (side + spacing)));
            }
            visible: view.artistPage && count > 0
            width: parent.width
            orientation: ListView.Horizontal
            clip: true
            spacing: T.pad
            property int columns: Math.max(2, Math.floor((width + spacing) / T.cardMinWidth))
            property real side: (width - (columns - 1) * spacing) / columns
            height: side + T.cardCaptionHeight
            model: albumRail
            delegate: AlbumCard {
                required property var modelData
                colors: view.colors
                width: rail.side
                height: rail.height
                entry: modelData
                onClicked: n.open(entry)
                onPlay: n.play(entry)
            }
        }
        LabelText {
            visible: (view.album || view.artistPage) && view.filled
            height: implicitHeight + (T.tight ? 11 : 12)
            verticalAlignment: Text.AlignTop
            font.pixelSize: T.shelfTitle
            font.bold: true
            font.letterSpacing: -0.65
            color: view.colors.text
            text: "Titres"
        }
        SongNames {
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
        number: index + 1
        banded: index % 2 === 0
        current: entry.key === n.now.key && !!entry.key
        onClicked: n.open(entry)
        Rectangle {
            anchors.fill: parent
            visible: view.searchReady && view.activeFocus && row.ListView.isCurrentItem
            radius: T.radius
            color: "transparent"
            border.color: view.colors.focusRing
            border.width: T.border
        }
    }
    footer: LabelText {
        width: view.inner
        height: view.searching ? 0 : T.track
        visible: !view.searching
        color: view.colors.dim
        text: n.loading ? "Chargement…" : view.filled ? "" : !sourceSession.connected && !n.demo ? "Connectez une source dans les réglages." : "Aucun morceau"
    }
}
