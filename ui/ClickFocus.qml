import QtQuick

// Where the focus of the keyboard goes when nothing holds it. No click leaves it behind: a text field
// gives it back when the click is somewhere else, and what Tab had outlined loses its outline. It lies
// over the page, to see every click first and to let it through. The menus and the dialogs are above it
// and look after their own.
Item {
    id: clicks
    // Has the focus when nothing on the page needs it.
    required property Item rest
    // What had it when the button went down, and where that was in the window.
    property Item prior: null
    property point place
    // What went out of sight with the keyboard. Tab goes on from there, and it has the keyboard again if it
    // comes back before anything else gets it, as the lyrics do once those of the next song are there.
    property Item gone: null
    anchors.fill: parent
    z: 1

    // Whether the click belongs to this text field.
    function kept(item) {
        return item instanceof TextInput && item.contains(item.mapFromItem(null, place));
    }
    function release(item) {
        for (let over = item; over && item !== rest; over = over.parent) {
            if (over === parent)
                rest.forceActiveFocus(Qt.MouseFocusReason);
        }
    }
    function press(point) {
        place = point;
        prior = win.activeFocusItem;
        if (!kept(prior))
            release(prior);
    }
    // What was clicked has answered. A field that the click opened keeps the focus.
    function settle() {
        const item = win.activeFocusItem;
        if (!(item instanceof TextInput) || item === prior && !kept(item))
            release(item);
        prior = gone = null;
    }
    // A menu or a dialog closed, and Qt gave the focus back without its outline. The keyboard needs
    // it, the pointer does not.
    function resume(keyed) {
        const item = win.activeFocusItem;
        if (!keyed)
            settle();
        else if (item?.visualFocus === false)
            item.focusReason = Qt.TabFocusReason;
    }
    // Something lies over the page, or still fades out. At its end, Qt gives the focus back to what had it.
    readonly property bool covered: win.menuOpen || !win.uncovered
    onCoveredChanged: Qt.callLater(land)
    // The window is new, or what had the focus went away. Qt also leaves it to what no longer shows, and its
    // keys would still press that. The song around a button has it then, or else the page.
    function land() {
        const item = win.activeFocusItem;
        if (!item || covered)
            return;
        if (item === rest) {
            if (gone?.visible)
                gone.forceActiveFocus(Qt.TabFocusReason);
            return;
        }
        let above = rest.parent;
        while (above && above !== item)
            above = above.parent;
        gone = item.visible ? null : item;
        if (!gone && !above)
            return;
        let holder = item.parent;
        while (holder && !(holder.visible && holder.focusPolicy & Qt.TabFocus))
            holder = holder.parent;
        if (holder)
            holder.forceActiveFocus(Qt.TabFocusReason);
        else
            rest.forceActiveFocus();
    }
    Connections {
        target: win
        function onActiveFocusItemChanged() {
            Qt.callLater(clicks.land);
        }
    }
    Connections {
        target: clicks.gone ?? win.activeFocusItem
        function onVisibleChanged() {
            Qt.callLater(clicks.land);
        }
    }
    // The page forwards its keys. Qt only finds the way from the outside of everything that hid.
    function step(event, forward) {
        let hidden = gone;
        while (hidden && !hidden.parent?.visible)
            hidden = hidden.parent;
        event.accepted = !!hidden;
        hidden?.nextItemInFocusChain(forward).forceActiveFocus(forward ? Qt.TabFocusReason : Qt.BacktabFocusReason);
    }
    Keys.onTabPressed: event => step(event, true)
    Keys.onBacktabPressed: event => step(event, false)
    PointHandler {
        acceptedButtons: Qt.AllButtons
        onActiveChanged: active ? clicks.press(point.scenePosition) : Qt.callLater(clicks.settle)
    }
}
