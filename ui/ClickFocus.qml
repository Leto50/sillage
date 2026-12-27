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
        prior = null;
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
    // The window is new, or what had the focus went away. The keys of the page then work from there.
    function land() {
        for (let at = rest.parent; at; at = at.parent) {
            if (at === win.activeFocusItem)
                rest.forceActiveFocus();
        }
    }
    Connections {
        target: win
        // Qt goes first. It may be about to give the focus back to the button of a menu that closes.
        function onActiveFocusItemChanged() {
            Qt.callLater(clicks.land);
        }
    }
    PointHandler {
        acceptedButtons: Qt.AllButtons
        onActiveChanged: active ? clicks.press(point.scenePosition) : Qt.callLater(clicks.settle)
    }
}
