import QtQuick
import QtQuick.Layouts

RowLayout {
    id: actions
    required property var entry
    property bool reveal: false
    property bool showEnqueue: false
    property bool alwaysShowMenu: false
    property bool showFavoriteIndicator: true
    property string duration: ""
    spacing: 0

    ActionButton {
        objectName: "enqueueShortcut"
        property bool mediaTarget: true
        visible: actions.showEnqueue && n.canQueue
        opacity: actions.reveal || hovered || activeFocus ? 1 : 0
        glyph: "plus"
        hint: qsTr("Add to queue")
        onClicked: n.enqueue(actions.entry)
    }
    LabelText {
        visible: !!actions.duration
        Layout.preferredWidth: T.row
        Layout.rightMargin: T.gap / 2
        horizontalAlignment: Text.AlignRight
        text: actions.duration
        font.pixelSize: T.small
        color: T.dim
    }
    ActionButton {
        id: overflow
        objectName: "mediaOverflow"
        property bool mediaTarget: true
        readonly property bool favorite: n.preference(actions.entry, false) === true
        readonly property bool disliked: n.preference(actions.entry, true) === true
        readonly property bool favoriteIndicator: favorite && actions.showFavoriteIndicator
        visible: mediaMenu.available(actions.entry)
        opacity: actions.alwaysShowMenu || actions.reveal || favoriteIndicator || disliked || hovered || activeFocus ? 1 : 0
        text: disliked ? "−" : favoriteIndicator ? "♥" : "⋯"
        implicitWidth: T.row
        tint: favoriteIndicator ? T.accent : T.text
        hint: disliked ? qsTr("Disliked · Media actions")
            : favorite ? qsTr("In favorites · Media actions") : qsTr("Media actions")
        onClicked: mediaMenu.showFor(actions.entry, overflow)
    }
}
