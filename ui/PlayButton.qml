import QtQuick

// The round button over a picture. It plays what the picture stands for, or pauses it.
GlassButton {
    id: button
    objectName: "playShortcut"
    required property var entry
    property var place: null
    // The pointer or the keyboard is on the card around it.
    property bool revealed: true
    readonly property bool held: n.isCurrent(entry)
    property bool mediaTarget: true
    visible: n.canPlay && entry.playable !== false && (revealed || activeFocus)
    fill: T.overlay
    focusPolicy: Qt.TabFocus
    glyph: held ? n.toggleGlyph : "play"
    hint: held ? n.toggleHint : qsTr("Play now")
    onClicked: n.toggle(entry, place)
    // The second press of a double click would pause what the first one started.
    onDoubleClicked: {}
}
