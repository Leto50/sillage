import QtQuick

// The name of a library page, with what it holds and what can be created there on the right.
Item {
    id: head
    property alias text: title.text
    property string tally: ""
    default property alias actions: side.data
    implicitHeight: title.height

    PageTitle {
        id: title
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
            anchors.verticalCenter: parent.verticalCenter
            visible: !!head.tally
            text: head.tally
            color: T.dim
            font.pixelSize: T.cardCredit
        }
    }
}
