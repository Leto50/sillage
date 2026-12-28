import Sillage 1.0
import QtQuick
import QtQuick.Controls

// The queue on the fullscreen scene: what plays, then what comes next. What came before waits
// above, for a scroll, and folds away again.
Item {
    id: panel
    // False once the pointer has rested long enough to hide.
    property bool pointing: true
    // The current entry stays on top until the user scrolls away from it.
    property bool following: true
    // The pointer is moving over the list. Rows stay still for it, and for the keyboard cursor,
    // then catch up with the playback.
    property bool browsing: false
    readonly property bool held: browsing
        || list.activeFocus && !!Window.activeFocusItem?.visualFocus || reorder.dragging
    property bool late: false
    // The entry that the user chose to play. The list goes there with the playback.
    property string picked: ""
    readonly property int current: n.currentEntry
    readonly property bool scrolling: list.moving || wheel.moving || bar.pressed || reorder.scrolling
    signal scrolled

    readonly property int rowHeight: T.track + T.pad
    readonly property int currentHeight: T.track + T.margin
    // The lines that name the parts of the queue. The one of the current entry waits above it, if
    // anything came before.
    readonly property int headHeight: T.pad + T.row
    readonly property int leadHeight: current > 0 ? headHeight : 0
    readonly property int earlierHeight: T.row + T.gap
    // How far the list is above its place on the current entry.
    property real lift: 0
    // The same at the start of a scroll, and whether that scroll goes up.
    property real begun: 0
    property bool rising: false
    // A small scroll up opens the earlier entries, with room for this many. One down closes them.
    readonly property int opening: {
        const space = list.height - earlierHeight - headHeight - currentHeight;
        return Math.min(current, Math.max(1, Math.min(2, Math.floor(space / rowHeight))));
    }
    readonly property int span: current > 0 ? leadHeight + opening * rowHeight + earlierHeight : 0
    // From 0 to 1 as the earlier entries come into view, with the names of both parts.
    property real roaming: following ? 0 : 1
    Behavior on roaming { NumberAnimation { duration: T.fast; easing.type: T.curve } }
    readonly property real naming: roaming * Math.max(0, Math.min(1, lift / (headHeight + earlierHeight)))
    // The origin is said once: with the current entry, or below it while its line is hidden.
    readonly property bool sourced: !!n.originName || n.originPlace > 0
    // Text and covers share the left edge of the lyrics.
    readonly property int indent: T.margin * 0.75
    // Entries further from the current one fade, until the user looks through the list.
    property real depth: browsing || reorder.dragging || !following ? 0 : 1
    Behavior on depth {
        NumberAnimation {
            duration: T.slow || T.fast
            easing.type: T.curve
        }
    }

    Keys.onPressed: event => arrows.press(event, panel)
    onPointingChanged: if (!pointing)
        browsing = false
    onHeldChanged: if (!held && late)
        Qt.callLater(settle)
    onScrollingChanged: if (!scrolling)
        Qt.callLater(rest)
    Component.onCompleted: n.numberQueue(true)
    Component.onDestruction: {
        n.numberQueue(false);
        n.listLess();
    }

    function leave(started) {
        // A scroll may take over an animation that still goes on from the last one.
        if (started && !wheel.sliding)
            begun = lift;
        following = false;
        browsing = true;
        reading.restart();
        scrolled();
    }
    // Top of the current row once every row above has its final height.
    function place(slot) {
        let to = slot.y + leadHeight, above;
        for (let at = current - 1; (above = list.itemAtIndex(at)); --at)
            to += above.restHeight - above.height;
        return to;
    }
    // The same, or NaN without a current row. From far away, the list first jumps near it, since
    // rows that do not exist yet have no exact place.
    function home() {
        if (current < 0 || list.height <= 0)
            return NaN;
        list.forceLayout();
        if (!list.itemAtIndex(current)) {
            const below = list.indexAt(1, list.contentY + list.height / 2) < current;
            list.positionViewAtIndex(current, ListView.Beginning);
            list.contentY = Math.max(list.originY, Math.min(list.contentY + (below ? -1 : 1) * list.height / 2,
                list.originY + list.contentHeight - list.height));
        }
        const slot = list.itemAtIndex(current);
        return slot ? place(slot) : NaN;
    }
    // Bring the current entry back to its place.
    function settle(animated = true) {
        late = held && following;
        if (!following || held)
            return;
        const to = home();
        if (isNaN(to))
            return;
        if (animated && T.slow) {
            wheel.slide(to);
            return;
        }
        wheel.stop();
        list.contentY = to;
    }
    function goHome() {
        following = true;
        browsing = false;
        settle();
    }
    // A wheel stops on the current entry from both sides, and opens or closes the earlier ones in
    // one step.
    function aim(from, to) {
        const slot = list.itemAtIndex(current);
        if (!slot || !span)
            return to;
        const closed = place(slot), open = closed - span;
        if (to < from)
            return from > closed + 1 ? Math.max(to, closed) : from > open ? Math.min(to, open) : to;
        return from < open - 1 ? Math.min(to, open) : from < closed ? Math.max(to, closed) : to;
    }
    // A list that ends up on the current entry follows it again.
    function rest() {
        if (following || scrolling || wheel.sliding)
            return;
        look();
        if (lift <= -rowHeight / 3 || span && lift >= span - 1)
            return;
        // Between both places, the list goes on in the direction of the scroll.
        const near = begun > -rowHeight / 3 && begun <= span + 1;
        const still = Math.abs(lift - begun) <= T.gap / 2;
        if (span && (near && !still ? rising : (near ? begun : lift) > span / 2))
            wheel.slide(home() - span);
        else
            goHome();
    }
    // See where the list is, and list more entries before the user reaches the last one.
    function look() {
        // New entries count once they have their place.
        if (!following)
            list.forceLayout();
        const slot = list.itemAtIndex(current);
        const middle = list.indexAt(1, list.contentY + list.height / 2);
        lift = slot ? slot.y + leadHeight - list.contentY : middle < current ? span + list.height : -list.height;
        if (following)
            return;
        const behind = list.contentY - list.originY;
        // A list in motion waits, since new rows could hold up a frame.
        const ahead = list.height * (scrolling || wheel.sliding ? 1 : 3);
        if (list.contentHeight - behind - list.height < ahead)
            n.listMore(false);
        if (behind < ahead)
            n.listMore(true);
    }
    function advance() {
        const arrived = !!picked && picked === n.now.key;
        // Long after the last scroll, nobody reads the list anymore.
        if (arrived || !reading.running)
            following = true;
        if (arrived) {
            picked = "";
            browsing = false;
        }
    }
    Connections {
        target: player
        function onCurrentEntryChanged() {
            // The current track changes right after its place.
            Qt.callLater(panel.advance);
            Qt.callLater(panel.settle);
            Qt.callLater(panel.look);
        }
    }
    Timer {
        id: reading
        interval: 30000
    }
    QueueFold {
        id: fold
        objectName: "queueEarlier"
        x: panel.indent
        y: (panel.naming - 1) * panel.earlierHeight
        z: 1
        width: list.width - x - T.gap
        height: T.row
        visible: opacity > 0
        opacity: panel.naming
        onClicked: panel.goHome()
    }
    ListView {
        id: list
        objectName: "immersiveQueueList"
        anchors.fill: parent
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        keyNavigationEnabled: false
        // The row before the first one that shows has to exist for the keyboard.
        displayMarginBeginning: 1
        currentIndex: -1
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Queue")
        model: n.entries
        FocusReveal {
            view: list
            bare: true
            // The name of the earlier entries lies over the first ones.
            before: panel.current > 0 ? panel.earlierHeight : 0
        }
        Component.onCompleted: panel.settle(false)
        onHeightChanged: panel.settle(false)
        onModelChanged: {
            panel.advance();
            panel.settle(false);
        }
        onMovementStarted: {
            wheel.stop();
            panel.leave(true);
        }
        property real last: 0
        onContentYChanged: {
            if (!panel.following && !wheel.sliding)
                panel.rising = contentY < last;
            last = contentY;
            Qt.callLater(panel.look);
        }
        ScrollBar.vertical: ThemeScrollBar {
            id: bar
            // Beside the rows, so that it never covers their durations.
            parent: panel
            anchors.left: list.right
            anchors.top: list.top
            anchors.bottom: list.bottom
            policy: ScrollBar.AlwaysOn
            visible: opacity > 0
            opacity: panel.pointing && (panel.browsing || !panel.following) && size < 1 ? 1 : 0
            onPressedChanged: if (pressed) {
                wheel.stop();
                panel.leave(true);
            }
            Behavior on opacity { NumberAnimation { duration: T.fast } }
        }
        HoverHandler {
            // Content that scrolls under a resting pointer reports changes too, so compare
            // positions in the window.
            property point last
            function follow() {
                const at = point.scenePosition;
                if (!hovered)
                    panel.browsing = false;
                else if (at.x !== last.x || at.y !== last.y) {
                    panel.browsing = true;
                    if (!panel.following)
                        reading.restart();
                }
                last = at;
            }
            onHoveredChanged: follow()
            onPointChanged: follow()
        }

        delegate: Item {
            id: slot
            required property var modelData
            required property int index
            readonly property bool earlier: modelData.place === "earlier"
            readonly property bool opensNext: modelData.place === "upcoming" && index === panel.current + 1
            readonly property bool current: modelData.place === "current"
            readonly property bool held: !!modelData.id && reorder.held === modelData.id
            readonly property real rowTop: row.y
            readonly property Item target: row
            readonly property QueueSlide slide: QueueSlide {
                mover: reorder
                index: slot.index
            }
            // Everything dissolves at both ends of the list, below the name of the earlier entries.
            function edge(item) {
                const top = y + item.y + slide.y - list.contentY;
                return Math.max(0, Math.min(1, 1 + 2 * Math.min(top - panel.naming * panel.earlierHeight,
                    list.height - top - item.height) / item.height));
            }
            // The name of the upcoming entries leaves softly when one of them becomes the current one.
            property real naming: current ? 0 : 1
            Behavior on naming {
                enabled: T.slow > 0
                NumberAnimation { duration: T.fast; easing.type: T.curve }
            }
            readonly property bool named: current && panel.naming > 0
            readonly property int restTop: opensNext ? panel.headHeight : current ? panel.leadHeight : 0
            readonly property int restHeight: restTop + (current ? panel.currentHeight : panel.rowHeight)
            width: ListView.view.width
            height: row.y + row.height
            // Rows above change their height along with the track.
            onYChanged: if (current && panel.following)
                Qt.callLater(panel.settle)
            Loader {
                id: name
                active: slot.opensNext || slot.current && panel.leadHeight > 0
                x: panel.indent
                y: T.pad
                width: parent.width - x - T.gap
                height: T.row
                // It comes once there is room for it.
                opacity: slot.edge(name) * Math.max(0, 4 * row.y / panel.headHeight - 3)
                    * Math.max(slot.naming, slot.current ? panel.naming : 0)
                visible: opacity > 0
                sourceComponent: Item {
                    QueueHead {
                        anchors.fill: parent
                        title: slot.named ? qsTr("Continue playing")
                            : n.stopsAfterCurrent ? qsTr("Stops after this track") : qsTr("Up next")
                        strong: n.stopsAfterCurrent || panel.naming > 0
                        details: clear.asking ? 0 : slot.named ? (panel.sourced ? 1 : 0)
                            : panel.sourced ? 1 - panel.naming : 1
                    }
                    // At the end of the line that names what it clears, above the menus of the rows.
                    ClearQueue {
                        id: clear
                        objectName: "clearQueue"
                        x: parent.width - width
                        offered: slot.opensNext && n.canClearUpcoming
                        visible: offered && opacity > 0
                        opacity: panel.pointing ? 1 : 0
                        Behavior on opacity { NumberAnimation { duration: T.fast } }
                    }
                }
            }
            // A playlist numbers its tracks in the margin, where nothing moves for them.
            LabelText {
                objectName: "queueNumber"
                visible: n.originSize > 0 && slot.modelData.number > 0 && row.growth < 1 && !row.gripped
                transform: slot.slide
                width: panel.indent - T.gap
                y: row.y
                height: row.height
                horizontalAlignment: Text.AlignRight
                text: slot.modelData.number || ""
                color: T.dim
                font.pixelSize: T.small
                opacity: row.opacity * 0.7 * (1 - row.growth)
            }
            Track {
                id: row
                readonly property real edge: slot.edge(row)
                readonly property bool marked: revealActions || visualFocus
                property real dim: marked ? 0 : slot.earlier ? 0.38
                    : 0.06 * Math.min(9, Math.abs(slot.index - panel.current))
                Behavior on dim {
                    enabled: T.fast > 0
                    NumberAnimation { duration: T.slow || T.fast; easing.type: T.curve }
                }
                y: slot.restTop
                transform: slot.slide
                Behavior on y {
                    enabled: T.slow > 0 && !reorder.quiet
                    NumberAnimation {
                        duration: T.slow * 2
                        easing.type: T.curve
                    }
                }
                width: parent.width
                entry: slot.modelData
                immersive: true
                pointing: panel.pointing
                current: slot.current
                upcoming: slot.modelData.place === "upcoming"
                opacity: slot.held ? 0 : (marked ? 1 : edge) * (1 - dim * (slot.earlier ? 1 : panel.depth))
                    * reorder.clearing(slot.y + y + slot.slide.y)
                onClicked: {
                    panel.picked = current ? "" : entry.key || "";
                    if (current)
                        n.cmd(Source.Toggle);
                    else
                        n.playQueued(entry);
                }
            }
        }
        // Room for the name of the earlier entries.
        header: Item { height: panel.current > 0 ? panel.earlierHeight : 0 }
        // Room for the current entry on top, even when little follows it.
        footer: Item {
            readonly property int upcoming: list.count - 1 - panel.current
            width: list.width
            height: panel.current < 0 ? T.track : Math.max(upcoming ? 0 : T.track, list.height - panel.currentHeight
                - (upcoming ? panel.headHeight + upcoming * panel.rowHeight : 0))
            LabelText {
                visible: !parent.upcoming
                height: T.track
                leftPadding: panel.indent
                text: qsTr("No upcoming tracks")
                color: T.dim
            }
        }
    }
    QueueMover {
        id: reorder
        objectName: "immersiveQueueMover"
        view: list
        rowHeight: panel.rowHeight
        // The current entry stays the highest one.
        ceiling: () => {
            const slot = list.itemAtIndex(panel.current);
            return slot ? panel.place(slot) : list.originY;
        }
        onScrolled: {
            wheel.stop();
            panel.leave(panel.following);
        }
        row: Track {
            entry: reorder.entry
            immersive: true
            lifted: true
        }
    }
    WheelScroll {
        id: wheel
        view: list
        step: panel.rowHeight * 2
        aim: panel.aim
        onArrived: panel.rest()
        onScrolled: {
            panel.leave(!panel.scrolling);
            // Without animations, the list is already at rest.
            Qt.callLater(panel.rest);
        }
    }
}
