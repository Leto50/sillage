import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// What identifies a song, each value under its own name, so that no artist is taken for an album.
GridLayout {
    id: specs
    property QtObject colors: T
    required property var entry
    readonly property int valueSize: T.tight ? 13 : 15
    // The artists take a line of their own in what an open panel leaves of a small window. So does the
    // album, unless its whole name fits beside the short facts.
    readonly property bool narrow: width < 320
    readonly property bool apart: narrow && record.implicitWidth > width
        - [released, length].reduce((room, fact) => room + (fact.visible ? fact.implicitWidth + columnSpacing : 0), 0)
    columns: narrow ? 3 : 5
    columnSpacing: narrow ? 14 : T.tight ? 20 : 30
    rowSpacing: T.tight ? 6 : 10

    component Spec: Item {
        id: spec
        property string label
        default property alias value: line.data
        Layout.minimumWidth: 0
        Layout.alignment: Qt.AlignTop
        implicitWidth: Math.ceil(Math.max(caption.implicitWidth, line.implicitWidth))
        implicitHeight: line.y + line.height
        LabelText {
            id: caption
            width: parent.width
            height: T.tight ? 17 : 20
            text: spec.label
            color: specs.colors.dim
            font.pixelSize: T.cardCredit
        }
        RowLayout {
            id: line
            y: caption.height + (T.tight ? 0 : 1)
            width: parent.width
            height: Math.max(T.tight ? 20 : 22, implicitHeight)
            spacing: 0
        }
    }
    component Value: LabelText {
        color: specs.colors.text
        font.pixelSize: specs.valueSize
        font.weight: T.semibold
    }
    readonly property var artists: (entry.artists || []).filter(artist => artist.title)

    // Several names wrap when the album needs the room too.
    Spec {
        objectName: "songArtists"
        visible: specs.artists.length > 0 || !!specs.entry.artist
        label: specs.artists.length > 1 ? qsTr("Artists") : qsTr("Artist")
        Layout.columnSpan: specs.narrow ? 3 : 1
        Layout.fillWidth: true
        Layout.preferredWidth: natural
        Layout.maximumWidth: natural
        Layout.minimumWidth: Math.min(natural, 90)
        // The separators and the icon of the last name take a little more than the plain text.
        readonly property int natural: Math.ceil(names.advanceWidth) + 3 * specs.artists.length + 12
        TextMetrics {
            id: names
            text: specs.artists.length ? specs.artists.map(artist => artist.title).join(", ") : specs.entry.artist || ""
            font.family: T.family
            font.pixelSize: specs.valueSize
            font.weight: T.semibold
        }
        FactLine {
            Layout.fillWidth: true
            colors: specs.colors
            links: specs.artists.length ? specs.artists : [{title: specs.entry.artist || ""}]
            fontSize: specs.valueSize
            weight: T.semibold
            ink: specs.colors.text
        }
    }
    Spec {
        id: record
        objectName: "songAlbum"
        visible: !!specs.entry.album?.title
        label: qsTr("Album")
        Layout.columnSpan: specs.apart ? 3 : 1
        Layout.fillWidth: true
        Layout.maximumWidth: implicitWidth
        Layout.minimumWidth: Math.min(implicitWidth, specs.narrow ? 60 : 90)
        MediaCredits {
            Layout.fillWidth: true
            colors: specs.colors
            tint: specs.colors.text
            entry: specs.entry
            showArtists: false
            showAlbum: true
            lines: specs.apart ? 2 : 1
            fontSize: specs.valueSize
            weight: T.semibold
        }
        Glyph {
            visible: n.canBrowse && !!specs.entry.album?.key
            // The icon has room on both sides that the text does not need.
            Layout.leftMargin: -1
            Layout.rightMargin: -3
            glyph: "chevron-right"
            size: 15
            color: specs.colors.text
            opacity: 0.75
        }
    }
    Spec {
        id: released
        visible: !!year.text
        label: qsTr("Year")
        Value {
            id: year
            objectName: "songYear"
            readonly property date day: new Date((specs.entry.releaseDate || "") + "T00:00:00")
            text: specs.entry.year ? String(specs.entry.year) : (specs.entry.releaseDate || "").slice(0, 4)
            ToolTip.visible: yearHover.hovered && !isNaN(day)
            ToolTip.text: isNaN(day) ? "" : day.toLocaleDateString(Qt.locale(), Locale.LongFormat)
            ToolTip.delay: T.tooltipDelay
            HoverHandler { id: yearHover }
        }
    }
    Spec {
        id: length
        visible: specs.entry.duration > 0
        label: qsTr("Length")
        Layout.fillWidth: specs.apart
        Value {
            objectName: "songLength"
            text: T.clock(specs.entry.duration)
        }
    }
    Item {
        visible: !specs.narrow
        Layout.fillWidth: true
    }
}
