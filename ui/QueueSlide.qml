import QtQuick

// Where a queue row stands on the screen while entries change places, relative to its slot in the
// list. Slots never move under a drag, so a cancelled one leaves nothing to undo.
Translate {
    id: slide
    required property QueueMover mover
    required property int index
    // Rows between the old place of the dragged entry and its new one make room for it.
    readonly property int steps: !mover.dragging ? 0
        : index > mover.from && index <= mover.to ? -1
        : index < mover.from && index >= mover.to ? 1 : 0
    property real room: steps * mover.rowHeight
    Behavior on room {
        enabled: T.fast > 0 && !slide.mover.quiet
        NumberAnimation { duration: T.fast; easing.type: T.curve }
    }
    // What is left of the way from the previous slot.
    property real rest: 0
    readonly property NumberAnimation travel: NumberAnimation {
        target: slide
        property: "rest"
        to: 0
        duration: T.fast
        easing.type: T.curve
    }
    y: room + rest

    function glide(distance) {
        travel.stop();
        rest = T.fast ? distance : 0;
        if (rest)
            travel.start();
    }
}
