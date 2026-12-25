import Sillage 1.0
import QtQuick
import QtQuick.Controls

// The names of the columns, above the songs. Each one puts the list in its order, unless the source
// of the list cannot.
Item {
    id: names
    property QtObject colors: T
    required property SongColumns columns
    implicitHeight: T.tight ? 26 : 34

    component Name: AbstractButton {
        id: column
        required property int order
        required property string hint
        // The word ends where the column does.
        property bool ending: false
        // It gives a playlist its own order back, and has nothing to do in that order.
        readonly property bool own: order === Source.AsListed
        readonly property bool sorts: n.list.offers(order) && (!own || n.list.order !== order)
        readonly property bool used: !own && sorts && n.list.order === order
        readonly property bool pointed: hovered || visualFocus
        readonly property int arrow: 13
        height: T.tight ? 24 : 30
        // The keyboard stays there once the order is back.
        enabled: sorts || activeFocus
        focusPolicy: Qt.TabFocus
        objectName: "sortBy" + order
        onClicked: n.list.sort(order)
        Accessible.role: sorts ? Accessible.Button : Accessible.StaticText
        Accessible.name: sorts ? hint : text
        Accessible.description: !used ? "" : n.list.reversed ? qsTr("Descending") : qsTr("Ascending")
        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()
        ToolTip.visible: own && sorts && hovered
        ToolTip.text: hint
        ToolTip.delay: T.tooltipDelay
        Row {
            id: line
            x: column.ending ? column.width - width : column.own ? (column.width - width) / 2 : 0
            height: parent.height
            spacing: 3
            layoutDirection: column.ending ? Qt.RightToLeft : Qt.LeftToRight
            LabelText {
                width: Math.min(implicitWidth, column.ending || column.own ? implicitWidth
                    : column.width - column.arrow - line.spacing)
                height: parent.height
                text: column.text
                color: column.used || column.pointed ? names.colors.text : names.colors.dim
                font.pixelSize: T.cardCredit
                font.weight: Font.Medium
                Behavior on color {
                    enabled: T.fast > 0
                    ColorAnimation { duration: T.fast }
                }
            }
            // The order in use, or the one that a click would give.
            Glyph {
                objectName: "sortArrow"
                visible: !column.own
                anchors.verticalCenter: parent.verticalCenter
                size: column.arrow
                glyph: column.used && n.list.reversed ? "chevron-down" : "chevron-up"
                color: column.used ? names.colors.mark : names.colors.dim
                opacity: column.used ? 1 : column.pointed ? 0.7 : 0
                Behavior on opacity {
                    enabled: T.fast > 0
                    NumberAnimation { duration: T.fast }
                }
            }
        }
        Rectangle {
            visible: column.visualFocus
            x: line.x - 6
            width: line.width + 12
            height: parent.height
            radius: T.radius - T.border
            color: "transparent"
            border.width: T.focusWidth
            border.color: names.colors.focusRing
        }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
    }
    // Above the places in the playlist, with a little more room for the pointer.
    Name {
        visible: names.columns.number > 0
        x: names.columns.pad - 6
        width: names.columns.number + 12
        order: Source.AsListed
        text: "#"
        hint: qsTr("Playlist order")
    }
    Name {
        x: names.columns.titleX
        width: names.columns.titleWidth
        order: Source.ByTitle
        text: qsTr("Title")
        hint: qsTr("Sort by title")
    }
    Name {
        visible: names.columns.artistWidth > 0
        x: names.columns.artistX
        width: names.columns.artistWidth
        order: Source.ByArtist
        text: qsTr("Artist")
        hint: qsTr("Sort by artist")
    }
    Name {
        visible: names.columns.albumWidth > 0
        x: names.columns.albumX
        width: names.columns.albumWidth
        order: Source.ByAlbum
        text: qsTr("Album")
        hint: qsTr("Sort by album")
    }
    Name {
        x: names.columns.timeX
        width: names.columns.time
        ending: true
        order: Source.ByDuration
        text: qsTr("Time")
        hint: qsTr("Sort by time")
    }
}
