import QtQuick

// A view that rests at its beginning stays there when its header changes height.
Connections {
    property bool resting: true
    function onContentYChanged() {
        resting = target.contentY <= target.originY;
    }
    // The view has already moved a short list back into its new bounds, but has not told yet.
    function onOriginYChanged() {
        if (resting && target.headerItem && !target.moving)
            target.contentY = target.originY;
    }
}
