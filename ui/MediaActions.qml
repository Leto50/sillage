import QtQuick
import QtQuick.Layouts

RowLayout {
    id: actions
    required property var entry
    property bool reveal: false
    property bool showEnqueue: false
    property bool alwaysShowMenu: false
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
        visible: mediaMenu.available(actions.entry)
        focusPolicy: Qt.TabFocus
        opacity: actions.alwaysShowMenu || actions.reveal || hovered || visualFocus ? 1 : 0
        text: "⋯"
        implicitWidth: T.row
        hint: qsTr("Media actions")
        onClicked: mediaMenu.toggleFor(actions.entry, overflow)
    }
}
