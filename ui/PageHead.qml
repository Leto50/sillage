import QtQuick

// The name of a library page, with what it holds and what can be created there on the right.
Item {
    id: head
    property QtObject colors: T
    property alias text: title.text
    property string tally: ""
    default property alias actions: tools.data
    implicitHeight: title.height

    PageTitle {
        id: title
        objectName: "pageName"
        colors: head.colors
        width: Math.min(implicitWidth, head.width - (side.width ? side.width + T.pad : 0))
        height: implicitHeight + (T.tight ? 9 : 18)
    }
    Row {
        id: side
        anchors.right: parent.right
        // Centred on the title, not on the room below it.
        y: Math.round((title.implicitHeight - height) / 2)
        spacing: T.pad
        LabelText {
            // The name of the page keeps its room.
            readonly property real room: head.width - title.implicitWidth - T.pad - (tools.width ? tools.width + T.pad : 0)
            anchors.verticalCenter: parent.verticalCenter
            visible: !!head.tally && (implicitWidth <= room || room > 90)
            width: Math.min(implicitWidth, room)
            text: head.tally
            color: head.colors.dim
            font.pixelSize: T.cardCredit
        }
        Row {
            id: tools
            spacing: T.pad
        }
    }
}
