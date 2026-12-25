import QtQuick
import QtQuick.Controls

// A menu on glass. A click outside closes it without reaching what lies there.
Menu {
    id: menu
    required property Item windowContent
    parent: windowContent
    margins: T.gap
    padding: 7
    modal: true
    // Keep Qt's modal input layer transparent.
    Overlay.modal: Item {}
    // A click outside. The pointer takes over from the keyboard.
    Overlay.onPressed: keyed = false
    background: PopupGlass {}
    onAboutToShow: win.openMenu = menu
    onClosed: {
        if (win.openMenu === menu)
            win.openMenu = null;
        clicks.resume(keyed);
    }
    // Whether the keyboard opened the menu, and still has it. The current choice then shows from the
    // start.
    property bool keyed: false
    function openedBy(source) {
        keyed = !source.hovered || !!source.visualFocus;
    }

    // The list inside measures itself only once it shows, which is too late to choose a place.
    function fullHeight() {
        let sum = topPadding + bottomPadding;
        for (let index = 0; index < count; ++index)
            sum += itemAt(index).height;
        return sum;
    }
    // Under the button that asks for the menu, or beside the pointer.
    function openNear(anchor, position) {
        const tall = fullHeight(), wide = implicitWidth;
        let point = anchor.mapToItem(windowContent, position ?? Qt.point(0, anchor.height));
        if (!position) {
            const button = anchor.mapToItem(windowContent, Qt.rect(0, 0, anchor.width, anchor.height));
            // From the right half of the window, the right ends are aligned.
            if (button.x + button.width / 2 > windowContent.width / 2)
                point.x = button.right - wide;
            if (windowContent.height - margins - point.y < tall) {
                if (button.top - tall >= margins)
                    point.y = button.top - tall;
                else if (button.left - wide >= margins)
                    // Never over the button: a second click there must only close the menu.
                    point = Qt.point(button.left - wide, button.top);
            }
        }
        // Open on the other side of the pointer near the right edge. Otherwise Qt shifts the menu
        // under it, and releasing the right button triggers the entry found there.
        if (position && point.x + wide > windowContent.width - margins && point.x - wide >= margins)
            point.x -= wide;
        openedBy(position ? {hovered: true} : anchor);
        popup(point);

        // Qt starts popup(position) with no current item. Select one so that
        // immediate keyboard activation works from both opening gestures.
        for (let index = 0; index < count; ++index) {
            const choice = itemAt(index);
            if (choice?.activeFocusOnTab) {
                currentIndex = index;
                break;
            }
        }
    }

    enter: Fade {}
    exit: Fade {
        from: 1
        to: 0
    }
}
