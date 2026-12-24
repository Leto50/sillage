import QtQuick
import QtQuick.Controls

// What every card of a media shares: the click, the keyboard, the menu and the pointer over it.
Control {
    id: card
    property QtObject colors: T
    required property var entry
    // What follows a song when it plays. See `play` in PlayerCommands.
    property var place: null
    readonly property bool mediaTarget: true
    readonly property bool pointed: hover.hovered
    readonly property bool revealed: pointed || context.focusWithin
    signal clicked
    padding: 0
    focusPolicy: n.canBrowse || context.enabled ? Qt.TabFocus : Qt.NoFocus
    Accessible.role: Accessible.Link
    Accessible.name: T.named(entry)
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
        // The second press of a double click would pause a song that the first one started.
        onDoubleClicked: {}
    }
    MediaContext {
        id: context
        entry: card.entry
        place: card.place
    }
    HoverHandler {
        id: hover
        cursorShape: n.canOpen(card.entry) ? Qt.PointingHandCursor : undefined
    }
}
