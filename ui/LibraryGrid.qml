import QtQuick
import QtQuick.Controls

GridView {
    id: grid
    objectName: "libraryGrid"
    function capturePosition() {
        return {offset: contentY - originY, index: currentIndex, count: count};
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
    header: LabelText {
        text: n.labels[n.page] || ""
        font.pixelSize: T.title
        font.bold: true
        height: T.dock
    }
    delegate: Item {
        required property var modelData
        width: grid.cellWidth
        height: grid.cellHeight
        AlbumCard {
            width: parent.width - T.pad
            height: parent.height
            entry: modelData
            onClicked: n.open(entry)
            onPlay: n.play(entry)
        }
    }
    footer: LabelText {
        text: n.loading ? "Chargement…" : grid.count ? "" : "Aucun élément"
        color: T.dim
    }
}
