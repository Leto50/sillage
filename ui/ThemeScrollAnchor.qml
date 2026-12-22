import QtQuick

// Keep the first visible item in place if a theme changes the view geometry.
QtObject {
    id: anchor
    required property var view
    required property real cellHeight
    property bool grid: false
    // How much of the top of the view lies behind the toolbar.
    property real inset: 0
    readonly property string geometry: [view.width, view.height, view.topMargin, view.bottomMargin,
        view.headerItem?.height ?? 0, cellHeight, grid ? view.cellWidth : 0].join(":")
    property var snapshot

    function remember() {
        if (snapshot || !view.visible)
            return;
        view.forceLayout();
        const line = view.contentY + inset;
        const index = view.indexAt(1, line);
        const item = index >= 0 ? view.itemAtIndex(index) : null;
        const start = (view.headerItem?.y ?? view.originY) - view.topMargin;
        snapshot = {
            page: n.page,
            geometry: geometry,
            index: item ? index : -1,
            offset: item ? line - item.y : Math.max(0, view.contentY - start)
        };
        Qt.callLater(restore);
    }

    function restore() {
        const previous = snapshot;
        snapshot = null;
        if (previous.page !== n.page || previous.geometry === geometry)
            return;
        view.cancelFlick();
        view.forceLayout();
        if (previous.index >= 0 && previous.index < view.count) {
            view.positionViewAtIndex(previous.index, grid ? GridView.Beginning : ListView.Beginning);
            const item = view.itemAtIndex(previous.index);
            if (item)
                view.contentY = item.y + Math.min(previous.offset, item.height - 1) - inset;
        } else {
            view.positionViewAtBeginning();
            view.contentY += previous.offset;
        }
        view.returnToBounds();
    }

    property Connections themeEvents: Connections {
        target: systemApp
        function onUpdatingThemeChanged() {
            if (systemApp.updatingTheme)
                anchor.remember();
        }
    }
}
