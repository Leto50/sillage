import QtQuick

// One row of cards under a name. What does not fit is one click away, unless the shelf has every row.
Item {
    id: shelf
    property QtObject colors: T
    property alias title: head.text
    property alias model: cards.model
    property alias delegate: cards.delegate
    property int columns: T.cards(width)
    readonly property real side: (width - (columns - 1) * T.cardSpacing) / columns
    // Under the picture of a card.
    property int caption: T.cardMargin + T.cardTitleHeight + T.cardCreditHeight
    // The count of the view follows its layout, which waits for this height.
    readonly property int count: model?.count ?? model?.length ?? 0
    // There is a page with everything.
    property bool expandable: false
    property bool whole: false
    readonly property int rows: whole ? Math.max(1, Math.ceil(count / columns)) : 1
    signal opened
    function focusFirst() {
        cards.itemAtIndex(0)?.forceActiveFocus(Qt.TabFocusReason);
    }
    visible: count > 0
    implicitHeight: head.height + cards.height

    ShelfHead {
        id: head
        width: parent.width
        colors: shelf.colors
        more: shelf.expandable && shelf.count > shelf.columns
        onOpened: shelf.opened()
    }
    GridView {
        id: cards
        y: head.height
        // One gap more than the row, so that the last card has room for its own.
        width: shelf.width + T.cardSpacing + 1
        height: shelf.rows * cellHeight - (shelf.rows > 1 ? T.wallSpacing : 0)
        cellWidth: shelf.side + T.cardSpacing
        cellHeight: Math.ceil(shelf.side) + shelf.caption + (shelf.rows > 1 ? T.wallSpacing : 0)
        interactive: false
        cacheBuffer: 0
        // Otherwise the first card of the next page would have the focus, without an outline.
        currentIndex: -1
    }
}
