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
    // The kind of all items, or nothing for a mixed shelf.
    required property string kind
    required property QtObject colors
    // Saved horizontal positions, by shelf ID.
    property var rails: ({})
    readonly property string form: layout === "list" || layout === "grid" ? layout : "row"
    // When nothing came at all, the page says it once for all its shelves.
    readonly property bool hidden: status === "empty" || ["failed", "retrying"].includes(home.outcome)
    readonly property int listRows: 5
    // Choose the treatment from the items, independently of shelf name or order.
    readonly property bool stations: form === "row" && kind === "station"
    readonly property bool strip: width < 700 || T.tight
    readonly property int stationColumns: strip
        ? Math.max(width < 320 ? 1 : 2, Math.min(5, Math.floor((width + T.cardSpacing) / (T.tight ? 197 : 245))))
        : Math.max(1, Math.min(count, 3))
    readonly property real stationWidth: (width - (stationColumns - 1) * T.cardSpacing)
        / (stationColumns + (strip ? 0 : 1.14))
    readonly property int stationHeight: strip ? (T.tight ? 55 : 80)
        : Math.max(175, Math.min((Window.window?.height ?? 0) < 1000 ? 246 : 285,
                                 Math.round((width - 2 * T.cardSpacing) / 3.84)))
    readonly property int columns: T.cards(width)
    readonly property real side: (width - (columns - 1) * T.cardSpacing) / columns
    readonly property int cardHeight: stations ? stationHeight
        : Math.ceil(side) + T.cardMargin + T.cardTitleHeight + (kind === "artist" ? 0 : T.cardCreditHeight)
    readonly property int count: items ? items.count : 0
    // Whether the source sent more than the shelf shows at once.
    readonly property bool overflowing: count > (form === "list" ? listRows
        : form === "grid" ? 2 * columns : stations ? stationColumns : columns)
    readonly property ListView rail: body.item?.rail ?? null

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
    // The space below belongs to the shelf, so that an empty one leaves no gap.
    bottomPadding: T.shelfSpacing
    height: hidden ? 0 : implicitHeight
    spacing: T.tight ? 8 : 12
    // A shelf is idle only when it is new. Requesting it while Qt still initializes `status` would
    // change the property under evaluation.
    Component.onCompleted: home.request(index)

    component Arrow: GlassButton {
        id: arrow
        required property int direction
        implicitWidth: T.tight ? 26 : 29
        implicitHeight: implicitWidth
        rightPadding: 0
        size: 17
        visible: shelf.form === "row" && shelf.status === "ready" && shelf.overflowing
        // At the end of the row, it keeps the keyboard until the next key.
        enabled: activeFocus || !!shelf.rail && !(direction < 0 ? shelf.rail.atXBeginning : shelf.rail.atXEnd)
        colors: shelf.colors
        fill: T.bg.hslLightness > 0.5 ? Qt.rgba(1, 1, 1, 0.45) : Qt.alpha(T.bg, 0.26)
        glyph: direction < 0 ? "chevron-left" : "chevron-right"
        hint: direction < 0 ? qsTr("Previous") : qsTr("Next")
        onClicked: body.item.advance(direction)
        Rectangle {
            anchors.fill: parent
            visible: !arrow.visualFocus
            radius: height / 2
            color: "transparent"
            border.width: T.border
            border.color: Qt.alpha(shelf.colors.text, 0.11)
        }
    }
    RowLayout {
        width: parent.width
        height: Math.max(T.tight ? 27 : 32, implicitHeight)
        spacing: T.tight ? 8 : 10
        Item {
            id: labels
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            readonly property int space: T.tight ? 9 : 12
            readonly property bool stacked: heading.implicitWidth + caption.implicitWidth + 3 * space > width
            implicitHeight: heading.implicitHeight + (stacked && caption.visible ? caption.implicitHeight : 0)
            LabelText {
                id: heading
                objectName: "shelfTitle"
                width: Math.min(implicitWidth, labels.width)
                color: shelf.colors.text
                text: shelf.title
                textFormat: Text.PlainText
                font.pixelSize: T.shelfTitle
                font.bold: true
                font.letterSpacing: -0.65
            }
            Rectangle {
                visible: !labels.stacked && !!caption.text
                x: heading.width + labels.space
                anchors.verticalCenter: parent.verticalCenter
                width: T.border
                height: T.body
                color: Qt.alpha(shelf.colors.text, 0.14)
            }
            LabelText {
                id: caption
                objectName: "shelfCaption"
                x: labels.stacked ? 0 : heading.width + 2 * labels.space
                y: labels.stacked ? heading.height : Math.round((heading.height - height) / 2)
                width: Math.max(0, labels.width - x)
                visible: !!text
                // Provenance comes from the producer and is shown as given.
                text: [shelf.subtitle, shelf.origin].filter(Boolean).join("  ·  ")
                textFormat: Text.PlainText
                color: shelf.colors.dim
                font.pixelSize: T.small
            }
        }
        MediaLink {
            objectName: "shelfMore"
            Layout.rightMargin: T.gap - 2
            visible: !!shelf.more && n.canBrowse && shelf.overflowing
            colors: shelf.colors
            text: qsTr("See all")
            tint: shelf.colors.mark
            font.pixelSize: T.cardCredit
            font.weight: Font.Medium
            onClicked: n.visit(shelf.more)
        }
        Arrow { direction: -1 }
        Arrow { direction: 1 }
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
                color: shelf.colors.dim
            }
        }
    }
    Component {
        id: failure
        Retry {
            colors: shelf.colors
            text: qsTr("This section could not be loaded.")
            onClicked: home.request(shelf.index)
        }
    }
    Component {
        id: row
        Item {
            readonly property alias rail: cards
            function advance(direction) {
                if (T.fullMotion) {
                    cards.flick(-direction * 1600, 0);
                } else if (shelf.stations) {
                    const first = Math.max(0, cards.indexAt(cards.contentX + cards.spacing + 1, 1));
                    const target = Math.max(0, Math.min(cards.count - 1, first + direction));
                    cards.positionViewAtIndex(target, ListView.Beginning);
                } else {
                    cards.contentX = Math.max(cards.originX, Math.min(cards.originX + cards.contentWidth - cards.width,
                                              cards.contentX + direction * (shelf.side + cards.spacing)));
                }
            }
            implicitHeight: shelf.cardHeight
            ListView {
                id: cards
                objectName: "shelfRow"
                anchors.fill: parent
                orientation: ListView.Horizontal
                clip: true
                spacing: T.cardSpacing
                reuseItems: true
                keyNavigationEnabled: false
                // The card before the first one that shows has to exist for the keyboard.
                displayMarginBeginning: 1
                currentIndex: -1
                model: shelf.items
                delegate: shelf.stations ? station : album
                FocusReveal {
                    view: cards
                    bare: true
                }
            }
            Component {
                id: album
                AlbumCard {
                    required property var modelData
                    required property int index
                    // A removed card loses its index before the next frame takes it away.
                    property bool pooled: false
                    enabled: index >= 0 && !pooled
                    ListView.onPooled: pooled = true
                    ListView.onReused: pooled = false
                    width: shelf.side
                    height: cards.height
                    lines: 1
                    colors: shelf.colors
                    entry: modelData
                    place: ({list: shelf.items, row: index})
                    onClicked: n.open(entry, place)
                }
            }
            Component {
                id: station
                StationCard {
                    required property var modelData
                    required property int index
                    // The keyboard must not reach a card that the view keeps for later.
                    property bool pooled: false
                    enabled: index >= 0 && !pooled
                    ListView.onPooled: pooled = true
                    ListView.onReused: pooled = false
                    colors: shelf.colors
                    entry: modelData
                    compact: shelf.strip
                    lead: index === 0 && !compact
                    width: shelf.stationWidth * (lead ? 2.14 : 1)
                    height: cards.height
                }
            }
            Component.onCompleted: shelf.restoreRail()
        }
    }
    Component {
        id: grid
        GridView {
            objectName: "shelfGrid"
            interactive: false
            // Room for the space that ends the last cell, and a pixel for rounding.
            rightMargin: -T.cardSpacing - 1
            // From the margin, so that the view counts its columns again when only that changes.
            cellWidth: (width - rightMargin - 1) / shelf.columns
            cellHeight: shelf.cardHeight + T.cardSpacing
            // Two rows at most. "See all" opens the rest when the source has a listing.
            implicitHeight: Math.min(2, Math.ceil(count / shelf.columns)) * cellHeight - T.cardSpacing
            model: shelf.items
            delegate: Item {
                required property var modelData
                required property int index
                // The view creates one more row than it shows.
                visible: index < 2 * shelf.columns
                enabled: index >= 0
                width: GridView.view.cellWidth
                height: GridView.view.cellHeight
                AlbumCard {
                    width: shelf.side
                    height: shelf.cardHeight
                    lines: 1
                    colors: shelf.colors
                    entry: modelData
                    place: ({list: shelf.items, row: index})
                    onClicked: n.open(entry, place)
                }
            }
        }
    }
    Component {
        id: list
        ListView {
            objectName: "shelfList"
            interactive: false
            currentIndex: -1
            implicitHeight: Math.min(shelf.listRows, count) * T.track
            model: shelf.items
            delegate: Track {
                required property var modelData
                required property int index
                visible: index < shelf.listRows
                enabled: index >= 0
                width: ListView.view.width
                colors: shelf.colors
                entry: modelData
                alternate: index % 2 === 0
                current: n.playsNow(entry.key)
                place: ({list: shelf.items, row: index})
                onClicked: n.open(entry, place)
            }
        }
    }
}
