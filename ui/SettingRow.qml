import QtQuick

// One subject of the settings: its name and what it changes on the left, its choices on a column that
// every subject shares. A narrow page puts them below the name.
Item {
    id: row
    property QtObject colors: parent?.colors ?? T
    property string name: ""
    property string note: ""
    default property alias choices: body.data
    readonly property bool slim: width < 760
    readonly property int aside: 236
    readonly property int gutter: 32
    Accessible.role: Accessible.Grouping
    Accessible.name: name
    Accessible.description: note
    width: parent ? Math.min(parent.width, 1150) : 0
    implicitHeight: Math.max(slim ? 0 : head.height, body.y + body.height)

    Column {
        id: head
        width: row.slim ? row.width : row.aside
        spacing: row.slim ? 2 : 5
        LabelText {
            width: parent.width
            visible: !!text
            text: row.name
            color: row.colors.text
            wrapMode: Text.Wrap
            font.pixelSize: 16
            font.weight: T.semibold
            font.letterSpacing: -0.2
        }
        LabelText {
            width: parent.width
            visible: !!text
            text: row.note
            wrapMode: Text.Wrap
            lineHeight: 1.1
            color: row.colors.dim
            font.pixelSize: 13
        }
    }
    Column {
        id: body
        readonly property QtObject colors: row.colors
        x: row.slim ? 0 : row.aside + row.gutter
        y: row.slim && head.height ? head.height + 13 : 0
        width: row.width - x
    }
}
