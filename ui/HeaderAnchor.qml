import QtQuick

// A view that rests at its beginning stays there when its header changes height.
Connections {
    property bool resting: true
    // Where the view began until now.
    property real start: 0
    function onContentYChanged() {
        resting = target.contentY <= target.originY;
    }
    // The view has already moved a short list back into its new bounds, but has not told yet. It may
    // also be on its way to a place further down, and correct its beginning by a rounding error.
    function onOriginYChanged() {
        const leaving = target.contentY > Math.max(start, target.originY) + 1;
        start = target.originY;
        if (resting && !leaving && target.headerItem && !target.moving)
            target.contentY = target.originY;
    }
}
