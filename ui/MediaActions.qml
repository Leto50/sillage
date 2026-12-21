import QtQuick
import QtQuick.Layouts

RowLayout {
    id: actions
    property QtObject colors: T
    required property var entry
    property bool overArt: false
    property bool playInDetail: false
    property bool reveal: false
    property bool showEnqueue: false
    property bool alwaysShowMenu: false
    property string duration: ""
    spacing: 0

    Item {
        visible: actions.showEnqueue && n.canQueueItem(actions.entry)
        implicitWidth: T.row
        implicitHeight: T.row

        ActionButton {
            colors: actions.colors
            objectName: "enqueueShortcut"
            property bool mediaTarget: true
            anchors.fill: parent
            visible: actions.reveal || activeFocus
            focusPolicy: Qt.TabFocus
            glyph: "plus"
            hint: qsTr("Add to queue")
            onClicked: n.enqueue(actions.entry)
        }
    }
    LabelText {
        visible: !!actions.duration
        Layout.preferredWidth: T.row
        Layout.rightMargin: T.gap / 2
        horizontalAlignment: Text.AlignRight
        text: actions.duration
        font.pixelSize: T.small
        color: actions.colors.dim
    }
    Item {
        visible: mediaMenu.available(actions.entry)
        implicitWidth: T.row
        implicitHeight: T.row

        ActionButton {
            id: overflow
            colors: actions.colors
            overArt: actions.overArt
            objectName: "mediaOverflow"
            property bool mediaTarget: true
            anchors.fill: parent
            visible: actions.alwaysShowMenu || actions.reveal || activeFocus
            focusPolicy: Qt.TabFocus
            glyph: T.immersive ? "" : "ellipsis"
            text: T.immersive ? "⋯" : ""
            hint: qsTr("Media actions")
            onClicked: mediaMenu.showFor(actions.entry, overflow, null, actions.playInDetail)
        }
    }
}
