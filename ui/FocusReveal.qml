import QtQuick

// Keeps what the keyboard reaches between the toolbar and the player of a page that scrolls.
Connections {
    required property Flickable view
    target: view.Window.window
    function onActiveFocusItemChanged() {
        reveal(view.Window.window.activeFocusItem);
    }
    function reveal(item) {
        let parent = item;
        while (parent && parent !== view.contentItem)
            parent = parent.parent;
        if (!parent)
            return;
        const top = item.mapToItem(view.contentItem, 0, 0).y;
        const bottom = top + item.height + T.pageBottom;
        const highest = top - T.pageTop - T.pad;
        if (top < view.contentY + T.pageTop)
            view.contentY = highest;
        else if (bottom > view.contentY + view.height)
            view.contentY = Math.min(highest, bottom - view.height);
        view.returnToBounds();
    }
}
