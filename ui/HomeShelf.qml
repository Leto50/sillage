import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// One home shelf. The producer suggests a layout. The renderer picks the form and the sizes.
Column {
    id: shelf
    objectName: "homeShelf"
    required property int index
    required property string shelfId
    required property string title
    required property string subtitle
    required property string origin
    required property string layout
    required property string more
    required property string status
    required property var items
    // Saved horizontal positions, by shelf ID.
    property var rails: ({})
    readonly property string form: layout === "list" || layout === "grid" ? layout : "row"
    readonly property bool hidden: status === "empty"
    readonly property int listRows: 5
    // Give the opening row a panoramic format without changing the source order.
    readonly property bool featured: index === 0 && form === "row"
    readonly property real featureWidth: width >= 850 ? (width - T.pad) / 2 : width * 0.88
    readonly property real featureHeight: Math.max(164, Math.min(250,
        Math.round(featureWidth * 0.44), Math.round((Window.window?.height ?? 780) * 0.32)))
    readonly property int columns: Math.max(3, Math.floor((width + T.pad) / T.cardMinWidth))
    readonly property real side: (width - (columns - 1) * T.pad) / columns
    readonly property real cardHeight: featured ? featureHeight : side + T.cardCaptionHeight
    readonly property int count: items ? items.count : 0
    readonly property Item rail: body.item?.rail ?? null

    function railOffset() {
        return rail ? rail.contentX - rail.originX : 0;
    }
    function restoreRail() {
        if (!rail || rails[shelfId] === undefined)
            return;
        rail.forceLayout();
        rail.contentX = rail.originX + rails[shelfId];
        rail.returnToBounds();
    }

    visible: !hidden
    height: hidden ? 0 : implicitHeight
    spacing: T.gap
    // A shelf is idle only when it is new. Requesting it while Qt still initializes `status` would
    // change the property under evaluation.
    Component.onCompleted: home.request(index)

    RowLayout {
        width: parent.width
        spacing: T.gap
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            LabelText {
                objectName: "shelfTitle"
                Layout.fillWidth: true
                text: shelf.title
                textFormat: Text.PlainText
                font.pixelSize: shelf.featured ? T.pageTitle : T.heading
                font.bold: true
            }
            LabelText {
                objectName: "shelfCaption"
                Layout.fillWidth: true
                visible: !!text
                // Provenance comes from the producer and is shown as given.
                text: [shelf.subtitle, shelf.origin].filter(Boolean).join("  ·  ")
                textFormat: Text.PlainText
                color: T.dim
                font.pixelSize: T.small
            }
        }
        ActionButton {
            visible: shelf.form === "row" && shelf.status === "ready" && !!shelf.rail
                && shelf.rail.contentWidth > shelf.rail.width
            glyph: "chevron-left"
            hint: qsTr("Previous")
            enabled: !!shelf.rail && !shelf.rail.atXBeginning
            onClicked: body.item.advance(-1)
        }
        ActionButton {
            visible: shelf.form === "row" && shelf.status === "ready" && !!shelf.rail
                && shelf.rail.contentWidth > shelf.rail.width
            glyph: "chevron-right"
            hint: qsTr("Next")
            enabled: !!shelf.rail && !shelf.rail.atXEnd
            onClicked: body.item.advance(1)
        }
        ActionButton {
            objectName: "shelfMore"
            visible: !!shelf.more && n.canBrowse
            text: qsTr("See all")
            tint: T.accent
            onClicked: n.visit(shelf.more)
        }
    }
    Loader {
        id: body
        width: parent.width
        sourceComponent: shelf.status === "failed" ? failure
            : shelf.status !== "ready" ? placeholder
            : shelf.form === "list" ? list
            : shelf.form === "grid" ? grid : row
    }

    Component {
        id: placeholder
        Item {
            implicitHeight: shelf.form === "list" ? T.track * 3 : shelf.cardHeight
            LabelText {
                objectName: "shelfLoading"
                anchors.verticalCenter: parent.verticalCenter
                text: qsTr("Loading…")
                color: T.dim
            }
        }
    }
    Component {
        id: failure
        RowLayout {
            spacing: T.gap
            LabelText {
                objectName: "shelfFailure"
                text: qsTr("This section could not be loaded.")
                color: T.dim
            }
            ActionButton {
                objectName: "shelfRetry"
                text: qsTr("Try again")
                tint: T.accent
                onClicked: home.request(shelf.index)
            }
        }
    }
    Component {
        id: row
        Item {
            readonly property alias rail: cards
            function advance(direction) {
                if (T.fullMotion)
                    cards.flick(-direction * 1600, 0);
                else
                    cards.contentX = Math.max(cards.originX, Math.min(cards.originX + cards.contentWidth - cards.width,
                                              cards.contentX + direction * ((shelf.featured ? shelf.featureWidth : shelf.side) + cards.spacing)));
            }
            implicitHeight: shelf.cardHeight
            ListView {
                id: cards
                objectName: "shelfRow"
                anchors.fill: parent
                orientation: ListView.Horizontal
                clip: true
                spacing: T.pad
                reuseItems: true
                model: shelf.items
                delegate: AlbumCard {
                    required property var modelData
                    featured: shelf.featured
                    width: featured ? shelf.featureWidth : shelf.side
                    height: cards.height
                    entry: modelData
                    onClicked: n.open(entry)
                    onPlay: n.play(entry)
                }
                Component.onCompleted: shelf.restoreRail()
            }
        }
    }
    Component {
        id: grid
        GridView {
            objectName: "shelfGrid"
            interactive: false
            cellWidth: width / shelf.columns
            cellHeight: shelf.cardHeight
            // Two rows at most. "See all" opens the rest when the source has a listing.
            implicitHeight: Math.min(2, Math.ceil(count / shelf.columns)) * cellHeight
            model: shelf.items
            delegate: Item {
                required property var modelData
                width: GridView.view.cellWidth
                height: GridView.view.cellHeight
                AlbumCard {
                    width: parent.width - T.pad
                    height: parent.height
                    entry: modelData
                    onClicked: n.open(entry)
                    onPlay: n.play(entry)
                }
            }
        }
    }
    Component {
        id: list
        ListView {
            objectName: "shelfList"
            interactive: false
            implicitHeight: Math.min(shelf.listRows, count) * T.track
            model: shelf.items
            delegate: Track {
                required property var modelData
                required property int index
                width: ListView.view.width
                entry: modelData
                alternate: index % 2 === 0
                current: !!entry.key && entry.key === n.now.key
                onClicked: n.open(entry)
            }
        }
    }
}
