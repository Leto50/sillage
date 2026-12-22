import QtQuick
import QtQuick.Controls

// What every card of a media shares: the click, the keyboard, the menu and the pointer over it.
Control {
    id: card
    property QtObject colors: T
    required property var entry
    readonly property bool mediaTarget: true
    readonly property bool pointed: hover.hovered
    readonly property bool revealed: pointed || context.focusWithin
    signal clicked
    signal play
    padding: 0
    focusPolicy: n.canBrowse || context.enabled ? Qt.TabFocus : Qt.NoFocus
    Accessible.role: Accessible.Link
    Accessible.name: entry.title || ""
    Accessible.description: T.kind(entry.kind)
    Accessible.onPressAction: card.clicked()
    Keys.onReturnPressed: card.clicked()
    Keys.onEnterPressed: card.clicked()
    Keys.onSpacePressed: card.clicked()
    Keys.forwardTo: [context]
    MouseArea {
        anchors.fill: parent
        enabled: n.canOpen(card.entry)
        cursorShape: Qt.PointingHandCursor
        onClicked: card.clicked()
    }
    MediaContext {
        id: context
        entry: card.entry
    }
    HoverHandler {
        id: hover
        cursorShape: n.canOpen(card.entry) ? Qt.PointingHandCursor : undefined
    }
}
