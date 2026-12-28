import QtQuick

// Keeps what the keyboard reaches in sight. The view moves only when it has to, and then shows as much
// as it can of what the control belongs to: its card, or its whole section with its name.
QtObject {
    id: reveal
    required property Flickable view
    // Nothing lies over the ends of the view, as the toolbar and the player do on a page.
    property bool bare: false
    property real before: bare ? 0 : T.pageTop
    readonly property real after: bare ? 0 : T.pageBottom
    // Between the toolbar and what comes back below it.
    readonly property real air: bare ? 0 : T.pad
    // A row of cards goes sideways.
    readonly property bool across: view.orientation === Qt.Horizontal
    readonly property string axis: across ? "contentX" : "contentY"
    readonly property real length: across ? view.width : view.height

    function size(item) {
        return across ? item.width : item.height;
    }
    // Where the view has to be to show an item at its start, or at its end.
    function start(item) {
        return item.mapToItem(view.contentItem, 0, 0)[across ? "x" : "y"] - before;
    }
    function end(item) {
        return start(item) + before + size(item) + after - length;
    }
    // Where it is, or goes.
    function place() {
        return glide.running ? glide.to : view[axis];
    }
    function whole(item) {
        return start(item) >= place() && end(item) <= place();
    }
    function partly(item) {
        return start(item) + size(item) > place() && end(item) - size(item) < place();
    }

    // The row that has the keyboard, if any. The list may change around it, or lose it. What comes to the
    // place of a lost row has it next, or else the last row.
    property int row: -1
    property bool lost: false
    readonly property Connections rows: Connections {
        target: reveal.view.model?.rowsRemoved ? reveal.view.model : null
        function onRowsInserted(parent, first, last) {
            if (first < reveal.row || first === reveal.row && !reveal.lost)
                reveal.row += last - first + 1;
        }
        function onRowsRemoved(parent, first, last) {
            if (first > reveal.row)
                return;
            reveal.lost = reveal.lost || last >= reveal.row;
            reveal.row = target.rowCount() ? Math.max(first, reveal.row - (last - first + 1)) : -1;
        }
        // A catalog moves one row at a time, and always up.
        function onRowsMoved(parent, from, last, to, place) {
            if (from === reveal.row)
                reveal.row = place;
            else if (from > reveal.row && place <= reveal.row)
                ++reveal.row;
        }
    }

    // The row that had the keyboard left the view. What takes its place has it next, and nothing does
    // when that is out of sight.
    function follow() {
        if (!view.activeFocus || win.activeFocusItem.visualFocus)
            return;
        const next = view.itemAtIndex?.(Math.min(row, view.count - 1));
        const target = next && (next.mediaTarget ? next : arrows.targets(next, [])[0]);
        if (target && partly(target)) {
            target.forceActiveFocus(Qt.TabFocusReason);
            // The view may have given it the focus already, without an outline.
            target.focusReason = Qt.TabFocusReason;
        } else {
            row = -1;
            view.contentItem.forceActiveFocus();
        }
    }
    // A menu or a dialog over the view takes the keyboard for a while. Its choice may remove the row, and Qt
    // gives the focus back to an item, not to a song: that item may be gone, or show another one. A page
    // without rows only has to show it again.
    property bool away: false
    readonly property Connections covers: Connections {
        target: clicks
        function onCoveredChanged() {
            if (clicks.covered)
                reveal.away = reveal.view.activeFocus;
            else if (reveal.away)
                reveal.regain();
            else
                reveal.show(win.activeFocusItem);
        }
    }
    // The row, header or footer that contains the item, if it belongs to this view.
    function holderOf(item) {
        while (item && item.parent !== view.contentItem)
            item = item.parent;
        return item;
    }
    function regain() {
        const item = win.activeFocusItem;
        const holder = holderOf(item);
        view.forceLayout();
        if (holder && (holder.index === undefined ? row < 0 : holder === view.itemAtIndex(row))) {
            show(item);
        } else {
            view.contentItem.forceActiveFocus();
            follow();
        }
    }
    function show(item) {
        if (!item || clicks.covered)
            return;
        // The view has the focus once that row is gone. It gives the focus to its first row, without an
        // outline, when it gets another list.
        const stray = item === view || item === view.currentItem && !item.visualFocus;
        if (stray)
            Qt.callLater(follow);
        // Otherwise the row would have it back with the next song that it shows.
        if (item === view)
            view.contentItem.forceActiveFocus();
        if (stray || item === view.contentItem)
            return;
        const holders = [];
        for (let at = item; at !== view.contentItem; at = at.parent) {
            if (!at)
                return;
            holders.push(at);
        }
        const index = holders[holders.length - 1].index;
        // This row has left the list, and is only there until the next frame.
        if (index < 0)
            return;
        row = index ?? -1;
        lost = false;
        const first = across ? view.originX - view.leftMargin : view.originY - view.topMargin;
        // The title of a page comes back with its first songs or cards, which may already show.
        const songs = bare || place() <= first || end(item) > first ? [] : arrows.targets(view.contentItem, []);
        const opening = songs.length > 0 && !songs.some(at => start(at) + size(at) <= start(item));
        if (!opening && whole(item))
            return;
        const group = holders.filter(at => size(at) <= length - before - after - air).pop() ?? item;
        const top = start(group) - air;
        const last = across ? view.originX + view.contentWidth + view.rightMargin
                            : view.originY + view.contentHeight + view.bottomMargin;
        const to = opening ? first : start(item) < place() ? top : Math.min(top, end(group));
        move(Math.max(first, Math.min(to, last - length)));
    }
    function move(to) {
        const from = view[axis], soon = glide.running;
        glide.stop();
        // What shows there has to exist for the next key.
        view[axis] = to;
        // A key that stays down is faster than this motion.
        if (T.fullMotion && !soon && Math.abs(to - from) <= view.height)
            view[axis] = from;
        glide.to = to;
        glide.start();
    }
    readonly property NumberAnimation glide: NumberAnimation {
        target: reveal.view
        property: reveal.axis
        duration: T.fast
        easing.type: T.curve
    }
    readonly property Connections keyboard: Connections {
        target: reveal.view.Window.window
        function onActiveFocusItemChanged() {
            reveal.show(target.activeFocusItem);
        }
    }
    // The user scrolls, or another page starts at its top.
    readonly property Connections scrolls: Connections {
        target: reveal.view
        function onMovementStarted() {
            reveal.glide.stop();
            // A hidden button or card must not pull this view back when it reappears.
            if (reveal.holderOf(clicks.gone))
                clicks.gone = null;
        }
    }
    readonly property Connections pages: Connections {
        target: n
        function onNavigated() {
            reveal.glide.stop();
        }
    }
}
