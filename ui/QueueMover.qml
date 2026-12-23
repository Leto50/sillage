import QtQuick

// Moves the upcoming entries of a queue view: with the pointer, or step by step from the keyboard
// and the menu. The dragged row is a copy, since the list may drop the original one while it
// scrolls. Nothing reaches the source before the pointer lets go.
// Delegates offer `slide`, `rowTop` (the place of the row in its slot) and `target` (its focus).
Item {
    id: mover
    required property ListView view
    required property int rowHeight
    // Draws the copy, from `entry` and `from`.
    required property Component row
    // How far up the list may scroll during a drag.
    property var ceiling: () => view.originY - view.topMargin
    property bool dragging: false
    // The button is down on a row, which may become a drag.
    property bool pressed: false
    readonly property bool scrolling: roll.running
    // Rows take new slots without moving on the screen.
    property bool quiet: false
    property var entry: null
    // The entry that the copy stands for.
    readonly property string held: entry?.id ?? ""
    property int from: -1
    property int to: -1
    // The movable entries around the dragged one.
    property int first: -1
    property int last: -1
    // Distance from the top of the row to the pointer.
    property real grip: 0
    // The demo has a list of rows instead of a model.
    readonly property bool plain: !(view.model instanceof QtObject)
    signal scrolled

    parent: view
    anchors.fill: parent
    z: 2
    // Only a drag covers the rows.
    containmentMask: QtObject {
        function contains(point: point): bool {
            return mover.dragging;
        }
    }

    function rowAt(index) {
        const rows = view.model;
        return index < 0 || index >= view.count ? null : plain ? rows[index] : rows.at(index);
    }
    function indexOf(id) {
        for (let index = 0; index < view.count; ++index)
            if (rowAt(index).id === id)
                return index;
        return -1;
    }
    // Top of a row in this view, or NaN while the list has no delegate for it.
    function topOf(index) {
        const slot = index < 0 ? null : view.itemAtIndex(index);
        return slot ? slot.y + slot.rowTop - view.contentY : NaN;
    }
    // How much of a row remains visible beside the copy, for views where the copy has no fill.
    function clearing(top) {
        const apart = Math.abs(top - view.contentY - copy.y) / rowHeight;
        return entry ? Math.max(0.15, Math.min(1, 1 - 4 * (0.7 - apart))) : 1;
    }
    function rowUnder(point) {
        if (point.x < 0 || point.x > width || point.y < 0 || point.y > height)
            return -1;
        const index = view.indexAt(1, point.y + view.contentY);
        return rowAt(index)?.movable && point.y >= topOf(index) ? index : -1;
    }
    function survey() {
        first = last = from;
        while (rowAt(first - 1)?.movable)
            --first;
        while (rowAt(last + 1)?.movable)
            ++last;
    }
    function begin() {
        finish();
        const at = handler.centroid.pressPosition, index = rowUnder(at);
        if (index < 0)
            return;
        entry = rowAt(index);
        from = to = index;
        grip = at.y - topOf(index);
        survey();
        dragging = true;
        n.mover = mover;
        follow();
    }
    function follow() {
        if (!dragging)
            return;
        const at = handler.centroid.position;
        const top = Math.max(-rowHeight / 2, Math.min(at.y - grip, height - rowHeight / 2));
        // Letting go beside the list changes nothing.
        const away = at.x < -T.row || at.x > width + T.row;
        copy.y = top;
        const under = view.indexAt(1, top + rowHeight / 2 + view.contentY);
        to = away ? from : Math.max(first, Math.min(last, under >= 0 ? under : top > height / 2 ? last : first));
        const edge = Math.min(T.track, height / 4);
        roll.speed = away ? 0 : Math.max(-1.5, Math.min(0, at.y / edge - 1))
            + Math.min(1.5, Math.max(0, 1 - (height - at.y) / edge));
    }
    function drop() {
        if (dragging)
            release(to !== from ? rowAt(to)?.id ?? "" : "");
    }
    function cancel() {
        if (!dragging)
            return;
        release("");
        // The button may still be down.
        handler.enabled = false;
        Qt.callLater(() => handler.enabled = true);
    }
    function release(place) {
        const gap = topOf(to);
        quiet = !!place;
        dragging = false;
        roll.speed = 0;
        n.mover = null;
        if (place) {
            n.moveUpcoming(entry, place);
            const index = indexOf(held);
            view.forceLayout();
            if (!view.itemAtIndex(index))
                view.positionViewAtIndex(index, ListView.Contain);
            // The entry lands in the gap, wherever the list puts its slot.
            const shift = topOf(index) - gap;
            if (shift)
                view.contentY += shift;
        }
        homing.start = copy.y;
        if (T.fast && !isNaN(topOf(indexOf(held))))
            homing.restart();
        else
            finish();
    }
    function finish() {
        homing.stop();
        quiet = false;
        entry = null;
    }
    // The queue changed under the drag.
    function refresh() {
        if (!dragging)
            return;
        const index = indexOf(held), row = rowAt(index);
        if (!row?.movable) {
            cancel();
            return;
        }
        from = index;
        survey();
        follow();
    }

    // Behind the rows, so that they still get their clicks.
    Item {
        parent: mover.view
        anchors.fill: parent
        z: -1
        // Everything but the movable rows keeps its usual gestures.
        containmentMask: QtObject {
            function contains(point: point): bool {
                return mover.dragging || mover.rowUnder(point) >= 0;
            }
        }
        DragHandler {
            id: handler
            objectName: "queueDrag"
            target: null
            // Fingers on a touch screen scroll the list.
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
            grabPermissions: PointerHandler.CanTakeOverFromAnything
            onActiveChanged: if (active)
                mover.begin()
            onCentroidChanged: if (active) // A release resets it first.
                mover.follow()
            onGrabChanged: transition => {
                mover.pressed = transition === PointerDevice.GrabPassive || transition === PointerDevice.GrabExclusive;
                if (transition === PointerDevice.UngrabExclusive)
                    mover.drop();
            }
            onCanceled: mover.cancel()
        }
    }
    HoverHandler {
        enabled: mover.dragging
        cursorShape: Qt.ClosedHandCursor
    }
    // From the press on: a quick hand passes both drag thresholds in one event, and some versions of
    // Qt then let the list scroll.
    Binding {
        target: mover.view
        property: "interactive"
        value: false
        when: mover.dragging || mover.pressed
    }
    Shortcut {
        sequence: "Escape"
        enabled: mover.dragging
        onActivated: mover.cancel()
    }
    FrameAnimation {
        id: roll
        // In screens of rows per second, from the distance to the edge.
        property real speed: 0
        running: mover.dragging && speed !== 0
        onTriggered: {
            const view = mover.view;
            const low = mover.ceiling();
            const high = view.originY + view.contentHeight + view.bottomMargin
                - (view.footerItem?.height ?? 0) - view.height;
            const wanted = view.contentY + speed * 10 * mover.rowHeight * Math.min(frameTime, 0.05);
            const next = speed < 0 ? Math.min(view.contentY, Math.max(low, wanted))
                : Math.max(view.contentY, Math.min(high, wanted));
            if (next === view.contentY)
                return;
            mover.scrolled();
            view.contentY = next;
            mover.follow();
        }
    }
    Connections {
        target: player
        function onCurrentEntryChanged() {
            mover.refresh();
        }
    }
    onVisibleChanged: if (!visible) {
        cancel();
        finish();
    }
    Component.onDestruction: if (n.mover === mover)
        n.mover = null

    // Steps from the keyboard and the menu. Both rows glide to their new slots.
    Connections {
        target: n
        enabled: mover.visible && !mover.dragging
        property var tops: ({})
        property real offset: 0
        property bool focused: false
        function onStepping(id, place) {
            mover.finish();
            tops = {};
            offset = mover.view.contentY;
            for (const moved of [id, place]) {
                const index = mover.indexOf(moved), slot = index < 0 ? null : mover.view.itemAtIndex(index);
                if (!slot)
                    continue;
                tops[moved] = mover.topOf(index) + slot.slide.y;
                if (moved === id)
                    focused = slot.target.visualFocus;
            }
            mover.quiet = true;
        }
        function onStepped(id) {
            const view = mover.view;
            view.forceLayout();
            // A plain list starts again from its top.
            if (mover.plain)
                view.contentY = offset;
            for (const moved in tops) {
                const index = mover.indexOf(moved), slot = index < 0 ? null : view.itemAtIndex(index);
                if (slot)
                    slot.slide.glide(tops[moved] - mover.topOf(index));
            }
            const index = mover.indexOf(id);
            if (focused && index >= 0) {
                view.positionViewAtIndex(index, ListView.Contain);
                view.itemAtIndex(index)?.target.forceActiveFocus(Qt.TabFocusReason);
            }
            focused = false;
            mover.quiet = false;
        }
    }

    Loader {
        id: copy
        objectName: "queueHeld"
        width: parent.width
        height: mover.rowHeight
        active: !!mover.entry
        sourceComponent: mover.row
        enabled: false
    }
    NumberAnimation {
        id: homing
        property real start: 0
        target: homing
        property: "way"
        property real way: 0
        from: 0
        to: 1
        duration: T.fast
        easing.type: T.curve
        onWayChanged: {
            if (!running)
                return;
            const end = mover.topOf(mover.indexOf(mover.held));
            if (!isNaN(end))
                copy.y = start + (end - start) * way;
        }
        onFinished: mover.finish()
    }
}
