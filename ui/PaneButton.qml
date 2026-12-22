import QtQuick

// A secondary button of a page. Straight on a photo it is clear glass. Elsewhere a fill keeps its
// text readable over every colour of the page, or it stays bare until the pointer is over it.
ActionButton {
    id: button
    property bool clear: false
    property bool bare: false
    pill: true
    background: Rectangle {
        id: pane
        readonly property bool pale: T.pageLuminance > 0
        readonly property color light: Qt.rgba(1, 1, 1, 1)
        readonly property real more: button.hovered ? pale ? 0.1 : 0.07 : 0
        radius: T.pill
        color: button.hovered ? button.colors.hover : button.bare ? "transparent" : button.colors.shade
        gradient: button.clear ? glass : null
        border.width: button.visualFocus ? T.focusWidth : button.bare && !button.clear ? 0 : T.border
        border.color: button.visualFocus ? button.colors.focusRing
            : button.clear && !pale ? Qt.alpha(light, 0.17) : button.colors.line
        Gradient {
            id: glass
            GradientStop { position: 0; color: Qt.alpha(pane.light, (pane.pale ? 0.85 : 0.18) + pane.more) }
            GradientStop { position: 1; color: Qt.alpha(pane.light, (pane.pale ? 0.58 : 0.08) + pane.more) }
        }
    }
}
