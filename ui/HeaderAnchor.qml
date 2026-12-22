import QtQuick

// A view that rests at its beginning stays there when its header changes height.
Connections {
    property real beginning: 0
    function onOriginYChanged() {
        if (target.headerItem && !target.moving && target.contentY === beginning)
            target.contentY = target.originY;
        beginning = target.originY;
    }
}
