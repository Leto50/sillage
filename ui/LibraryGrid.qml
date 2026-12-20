import QtQuick
import QtQuick.Controls

GridView {
    id: grid
    objectName: "libraryGrid"
    function capturePosition() {
        return {offset: contentY - originY, index: currentIndex, count: count};
    }
    function focusSearchResults() {
        if (!count)
            return;
        currentIndex = Math.max(0, currentIndex);
        positionViewAtIndex(currentIndex, GridView.Contain);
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
    cellHeight: cellWidth - T.pad + T.cardCaptionHeight
    model: catalog
    clip: true
    reuseItems: true
    ScrollBar.vertical: ThemeScrollBar {}
    ThemeScrollAnchor {
        view: grid
        grid: true
        cellHeight: grid.cellHeight
    }
    Component.onCompleted: Qt.callLater(positionViewAtBeginning)
    onAtYEndChanged: if (atYEnd && n.more && !n.loading)
        n.fetch()
    Connections {
        target: n
        function onNavigated() {
            Qt.callLater(grid.positionViewAtBeginning);
        }
    }
    header: Loader {
        width: grid.width - 2 * T.margin
        sourceComponent: n.page === "search" ? searchHeading : heading
    }
    Component {
        id: searchHeading
        SearchHeader {
            bottomPadding: T.pad
        }
    }
    Component {
        id: heading
        Item {
            height: T.headingHeight
            LabelText {
                text: n.labels[n.page] || ""
                font.pixelSize: T.pageTitle
                font.bold: true
                height: parent.height
            }
            ActionButton {
                objectName: "createPlaylist"
                anchors.right: parent.right
                anchors.rightMargin: T.pad
                anchors.verticalCenter: parent.verticalCenter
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
            width: parent.width - T.pad
            height: parent.height
            entry: modelData
            onClicked: n.open(entry)
            onPlay: n.play(entry)
        }
    }
    footer: LabelText {
        text: n.page === "search" ? "" : n.loading ? "Chargement…" : grid.count ? "" : "Aucun élément"
        color: T.dim
    }
}
