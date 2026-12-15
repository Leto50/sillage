import QtQuick
import QtQuick.Controls

GridView {
    id: grid
    leftMargin: T.margin
    rightMargin: T.margin
    topMargin: T.track + T.pad
    bottomMargin: T.dock + T.margin
    cellWidth: (width - 2 * T.margin) / Math.max(3, Math.floor((width - 2 * T.margin) / 174))
    cellHeight: cellWidth + T.row
    model: catalog
    clip: true
    reuseItems: true
    ScrollBar.vertical: ScrollBar {}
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
