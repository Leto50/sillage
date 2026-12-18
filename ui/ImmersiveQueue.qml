import Sillage 1.0
import QtQuick

// The queue on the fullscreen scene. Like the lyrics, it keeps the current entry in place: what
// played recedes above it and what comes next follows below.
ListView {
    id: list
    // False once the pointer has rested long enough to hide.
    property bool pointing: true
    // The reader is moving the pointer over the list. A track change also brings the controls
    // back, so a resting pointer does not count.
    property bool browsing: false
    onPointingChanged: if (!pointing)
        browsing = false
    // The list stays still for the pointer and for the keyboard cursor, then catches up with any
    // change it skipped.
    readonly property bool held: browsing || activeFocus && !!Window.activeFocusItem?.visualFocus
    property bool late: false
    onHeldChanged: if (!held && late)
        Qt.callLater(settle)
    readonly property int rowHeight: T.track + T.pad
    // Text and covers share the left edge of the lyrics.
    readonly property int indent: T.margin * 0.75
    // Entries further from the current one fade, until the reader points at the list.
    property real depth: browsing ? 0 : 1
    Behavior on depth {
        NumberAnimation {
            duration: T.slow || T.fast
            easing.type: T.curve
        }
    }
    HoverHandler {
        // Content that scrolls under a resting pointer reports changes too, so compare positions
        // in the window.
        property point last
        function follow() {
            const at = point.scenePosition;
            if (!hovered)
                list.browsing = false;
            else if (at.x !== last.x || at.y !== last.y)
                list.browsing = true;
            last = at;
        }
        onHoveredChanged: follow()
        onPointChanged: follow()
    }

    readonly property int current: n.currentEntry
    // Room for what played last above the current entry.
    readonly property real lead: rowHeight * Math.max(1, Math.min(2, Math.floor(height / rowHeight / 4)))
    // Bring the current entry back to its place.
    function settle(animated = true) {
        scroller.stop();
        late = held;
        if (current < 0 || held || height <= 0)
            return;
        forceLayout();
        const from = contentY;
        positionViewAtIndex(current, ListView.Contain);
        const row = itemAtIndex(current);
        if (!row)
            return;
        const bottom = Math.max(originY, originY + contentHeight - height);
        const to = Math.max(originY, Math.min(row.y - lead, bottom));
        if (!animated || !T.slow || Math.abs(to - from) > 2 * height) {
            contentY = to;
            return;
        }
        contentY = from;
        scroller.to = to;
        scroller.start();
    }
    Component.onCompleted: settle(false)
    onHeightChanged: settle(false)
    onModelChanged: settle(false)
    // The wheel also scrolls under a resting pointer.
    onMovementStarted: {
        scroller.stop();
        browsing = true;
    }
    Connections {
        target: player
        function onCurrentEntryChanged() {
            Qt.callLater(list.settle);
        }
    }
    NumberAnimation {
        id: scroller
        target: list
        property: "contentY"
        duration: T.slow * 2
        easing.type: T.curve
    }

    clip: true
    boundsBehavior: Flickable.StopAtBounds
    keyNavigationEnabled: false
    currentIndex: -1
    Accessible.role: Accessible.List
    Accessible.name: qsTr("Queue")
    model: n.entries

    delegate: Item {
        id: slot
        required property var modelData
        required property int index
        readonly property bool earlier: modelData.place === "earlier"
        readonly property bool opensNext: modelData.place === "upcoming" && index === list.current + 1
        readonly property real offset: y + row.y - list.contentY
        width: ListView.view.width
        height: row.y + row.height
        LabelText {
            visible: slot.opensNext
            x: list.indent
            y: T.pad
            height: T.row
            text: qsTr("Up next")
            color: T.dim
            font.weight: Font.DemiBold
            opacity: row.edge
        }
        Track {
            id: row
            // Rows dissolve at both ends of the list.
            readonly property real edge: Math.max(0, Math.min(1,
                1 + 2 * Math.min(slot.offset, list.height - slot.offset - height) / height))
            readonly property real distance: Math.abs(slot.index - list.current)
            y: slot.opensNext ? T.pad + T.row : 0
            width: parent.width
            entry: slot.modelData
            immersive: true
            compact: true
            pointing: list.pointing
            current: slot.modelData.place === "current"
            upcoming: slot.modelData.place === "upcoming"
            opacity: revealActions || visualFocus ? 1
                : edge * (slot.earlier ? 0.62 - 0.14 * list.depth * Math.min(2, distance)
                    : 1 - 0.06 * list.depth * Math.min(9, distance))
            onClicked: current ? n.cmd(Source.Toggle) : n.playQueued(entry)
            onVisualFocusChanged: if (visualFocus)
                list.positionViewAtIndex(slot.index, ListView.Contain)
        }
    }
    footer: LabelText {
        visible: list.current === list.count - 1
        height: visible ? T.track : 0
        leftPadding: list.indent
        text: qsTr("No upcoming tracks")
        color: T.dim
    }
}
