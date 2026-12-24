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

    enter: Fade {}
    exit: Fade {
        from: 1
        to: 0
    }
}
