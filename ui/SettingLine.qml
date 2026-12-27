import QtQuick

// One option on a line: its words, a note under them when there is something to add, its control.
Item {
    id: line
    property QtObject colors: parent?.colors ?? T
    property string text: ""
    property string note: ""
    default property alias control: side.data
    width: parent ? Math.min(parent.width, 620) : 0
    implicitHeight: Math.max(46, words.height + 6, side.height)

    Column {
        id: words
        anchors.verticalCenter: parent.verticalCenter
        width: line.width - (side.width ? side.width + 18 : 0)
        LabelText {
            width: parent.width
            visible: !!text
            text: line.text
            color: line.colors.text
            wrapMode: Text.Wrap
        }
        LabelText {
            width: parent.width
            visible: !!text
            text: line.note
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            color: line.colors.dim
            font.pixelSize: 13
        }
    }
    Row {
        id: side
        readonly property QtObject colors: line.colors
        readonly property string note: line.note
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        spacing: 18
    }
}
