import QtQuick
import QtQuick.Controls

GridView {
    id: grid
    objectName: "libraryGrid"
    property QtObject colors: T
    function capturePosition() {
        return {offset: contentY - originY, index: currentIndex, count: count};
    }
    function focusSearchResults() {
        if (!count)
            return;
        currentIndex = Math.max(0, currentIndex);
        positionViewAtIndex(currentIndex, GridView.Contain);
        contentY = Math.min(contentY, (currentItem?.y ?? 0) - T.pageTop);
        currentItem?.card.forceActiveFocus(Qt.TabFocusReason);
    }
    function restorePosition(position) {
        forceLayout();
        cancelFlick();
        currentIndex = position.index >= 0 && position.index < count ? position.index : -1;
        contentY = originY + position.offset;
        returnToBounds();
    }
    leftMargin: T.margin
    rightMargin: T.margin
    bottomMargin: T.pageBottom
    cellWidth: (width - 2 * T.margin) / Math.max(3, Math.floor((width - 2 * T.margin) / T.cardMinWidth))
    readonly property bool people: n.page === "artists" || n.page === "search" && n.category === "artist"
    // All albums or all shorter releases of one artist.
    readonly property bool releases: n.part === "albums" || n.part === "singles"
    cellHeight: cellWidth - T.pad + (people ? T.cardNameHeight : T.cardCaptionHeight)
    model: n.part === "albums" ? albumRail : n.part === "singles" ? singleRail : catalog
    // The count of the view follows its layout, which the header and the footer take part in.
    readonly property int held: model.count
    clip: true
    reuseItems: true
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
    Component.onCompleted: Qt.callLater(positionViewAtBeginning)
    onAtYEndChanged: if (atYEnd && n.more && !n.loading)
        n.fetch()
    Connections {
        target: n
        function onNavigated() {
            Qt.callLater(grid.positionViewAtBeginning);
        }
    }
    header: Column {
        width: grid.width - 2 * T.margin
        topPadding: n.page === "search" ? T.pageTop : T.titleTop
        Loader {
            width: parent.width
            sourceComponent: n.page === "search" ? searchHeading : heading
        }
    }
    Component {
        id: searchHeading
        SearchHeader {
            bottomPadding: T.pad
        }
    }
    Component {
        id: heading
        PageHead {
            colors: grid.colors
            text: n.part === "singles" ? qsTr("Singles and EPs") : n.labels[n.part || n.page] || ""
            tally: grid.releases ? [n.detail.title, n.part === "albums" ? T.albums(grid.held) : T.releases(grid.held)]
                                   .filter(Boolean).join("  ·  ") : ""
            ActionButton {
                objectName: "createPlaylist"
                visible: n.page === "playlists" && n.playlists.canCreate
                pill: true
                glyph: "plus"
                text: qsTr("New playlist")
                onClicked: playlistDialogs.create()
            }
        }
    }
    delegate: Item {
        required property var modelData
        readonly property alias card: media
        width: grid.cellWidth
        height: grid.cellHeight
        AlbumCard {
            id: media
            colors: grid.colors
            note: grid.releases ? modelData.year ? String(modelData.year) : T.release(modelData.albumType) : ""
            width: parent.width - T.pad
            height: parent.height
            entry: modelData
            onClicked: n.open(entry)
            onPlay: n.play(entry)
        }
    }
    footer: LabelText {
        text: n.page === "search" ? "" : n.loading ? "Chargement…" : grid.held ? "" : "Aucun élément"
        color: grid.colors.dim
    }
}
