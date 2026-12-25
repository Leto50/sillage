import QtQuick

Item {
    id: context
    required property var entry
    // What follows the entry when it plays. See `play` in PlayerCommands.
    property var place: null
    // Opens the menu, beside the pointer or under the entry.
    property var show: (anchor, position) => mediaMenu.showFor(entry, anchor, position, place)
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
        // A finger has no buttons, and would open the menu of all that it touches.
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad | PointerDevice.Stylus
        acceptedButtons: Qt.RightButton
        // Claim the click when media surfaces overlap, such as the compact queue.
        gesturePolicy: TapHandler.WithinBounds
        onTapped: point => context.show(context, point.position)
    }
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Menu || (event.key === Qt.Key_F10 && event.modifiers === Qt.ShiftModifier)) {
            event.accepted = true;
            context.show(context.parent, null);
        }
    }
}
