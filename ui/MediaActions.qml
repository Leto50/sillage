import QtQuick
import QtQuick.Layouts

RowLayout {
    id: actions
    required property var entry
    property bool reveal: false
    property bool remove: false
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
        id: overflow
        objectName: "mediaOverflow"
        property bool mediaTarget: true
        visible: mediaMenu.available(actions.entry)
        opacity: actions.reveal || actions.favorite || actions.disliked || hovered || activeFocus ? 1 : 0
        text: actions.disliked ? "−" : actions.favorite ? "♥" : "⋯"
        implicitWidth: T.row
        tint: actions.favorite ? T.accent : T.text
        hint: actions.disliked ? qsTr("Disliked · Media actions")
            : actions.favorite ? qsTr("In favorites · Media actions") : qsTr("Media actions")
        onClicked: mediaMenu.showFor(actions.entry, overflow)
    }
}
