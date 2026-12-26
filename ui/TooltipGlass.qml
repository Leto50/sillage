import QtQuick
import QtQuick.Controls

// One tooltip serves the whole window, and Qt makes it. Here it gets the glass of the menus, closer
// to the page than they are. It stays for as long as the pointer rests on a button, so the glass
// keeps the picture that it had when it came. It shows names of the source as they are written.
PopupGlass {
    id: glass
    // Only its arrival is animated. While a tooltip shows, Qt opens the next one without a delay.
    readonly property Transition coming: Fade {}
    radius: T.radius
    rise: 0.3
    live: false
    Component.onCompleted: {
        const tip = ToolTip.toolTip;
        tip.background = glass;
        tip.enter = coming;
        tip.horizontalPadding = 11;
        // Clear of the glass that some buttons share.
        tip.y = Qt.binding(() => -tip.implicitHeight - 8);
        (tip.contentItem as Text).textFormat = Text.PlainText;
    }
}
