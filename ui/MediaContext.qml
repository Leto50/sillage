import QtQuick

Item {
    id: context
    required property var entry
    // What follows the entry when it plays. See `play` in PlayerCommands.
    property var place: null
    anchors.fill: parent
    z: 1
    enabled: mediaMenu.available(entry)

    readonly property bool focusWithin: {
        const focused = Window.window?.activeFocusItem;
        for (let item = focused; item; item = item.parent) {
            if (item === context.parent)
                return true;
        }
        return false;
    }

    TapHandler {
        acceptedButtons: Qt.RightButton
        // Claim the click when media surfaces overlap, such as the compact queue.
        gesturePolicy: TapHandler.WithinBounds
        onTapped: point => mediaMenu.showFor(context.entry, context, point.position, context.place)
    }
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Menu || (event.key === Qt.Key_F10 && event.modifiers === Qt.ShiftModifier)) {
            event.accepted = true;
            mediaMenu.showFor(context.entry, context.parent, null, context.place);
        }
    }
}
