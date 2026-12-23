import QtQuick

// The names of the columns, above the songs.
Item {
    id: names
    property QtObject colors: T
    required property SongColumns columns
    implicitHeight: T.tight ? 26 : 34

    component Name: LabelText {
        height: T.tight ? 24 : 30
        color: names.colors.dim
        font.pixelSize: T.cardCredit
        font.weight: Font.Medium
    }
    Name {
        x: names.columns.titleX
        width: names.columns.titleWidth
        text: qsTr("Title")
    }
    Name {
        visible: names.columns.artistWidth > 0
        x: names.columns.artistX
        width: names.columns.artistWidth
        text: qsTr("Artist")
    }
    Name {
        visible: names.columns.albumWidth > 0
        x: names.columns.albumX
        width: names.columns.albumWidth
        text: qsTr("Album")
    }
    Name {
        x: names.columns.timeX + names.columns.time - width
        text: qsTr("Time")
    }
}
