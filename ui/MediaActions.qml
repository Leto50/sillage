import QtQuick
import QtQuick.Layouts

RowLayout {
    id: actions
    required property var entry
    property bool reveal: false
    property bool remove: false
    property bool showFavorite: false
    property bool showEnqueue: false
    property bool alwaysShowMenu: false
    spacing: 0
    readonly property bool favorite: n.preference(entry, false) === true
    readonly property bool disliked: n.preference(entry, true) === true
    ActionButton {
        objectName: "removeUpcoming"
        property bool mediaTarget: true
        visible: actions.remove
        opacity: actions.reveal || hovered || activeFocus ? 1 : 0
        glyph: "x"
        hint: qsTr("Remove from queue")
        onClicked: n.removeUpcoming(actions.entry)
    }
    ActionButton {
        objectName: "favoriteShortcut"
        property bool mediaTarget: true
        visible: actions.showFavorite
        enabled: n.preference(actions.entry, false) !== undefined && n.canSetPreference(actions.entry, false)
        opacity: actions.favorite || enabled && (actions.reveal || hovered || activeFocus) ? 1 : 0
        text: actions.favorite ? "♥" : "♡"
        implicitWidth: T.row
        tint: actions.favorite ? T.accent : T.dim
        hint: actions.favorite ? qsTr("Remove from favorites") : qsTr("Add to favorites")
        onClicked: n.setPreference(actions.entry, false, !actions.favorite)
    }
    ActionButton {
        objectName: "enqueueShortcut"
        property bool mediaTarget: true
        visible: actions.showEnqueue && n.canQueue
        opacity: actions.reveal || hovered || activeFocus ? 1 : 0
        glyph: "plus"
        hint: qsTr("Add to queue")
        onClicked: n.enqueue(actions.entry)
    }
    ActionButton {
        id: overflow
        objectName: "mediaOverflow"
        property bool mediaTarget: true
        visible: mediaMenu.available(actions.entry)
        readonly property bool favoriteIndicator: actions.favorite && !actions.showFavorite
        opacity: actions.alwaysShowMenu || actions.reveal || favoriteIndicator || actions.disliked || hovered || activeFocus ? 1 : 0
        text: actions.disliked ? "−" : favoriteIndicator ? "♥" : "⋯"
        implicitWidth: T.row
        tint: favoriteIndicator ? T.accent : T.text
        hint: actions.disliked ? qsTr("Disliked · Media actions")
            : actions.favorite ? qsTr("In favorites · Media actions") : qsTr("Media actions")
        onClicked: mediaMenu.showFor(actions.entry, overflow)
    }
}
