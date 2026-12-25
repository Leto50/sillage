import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// What identifies a song, each value under its own name, so that no artist is taken for an album.
GridLayout {
    id: specs
    property QtObject colors: T
    required property var entry
    readonly property int valueSize: T.tight ? 13 : 15
    // Names stay whole. The artists take a line of their own when the facts do not fit on one. So does
    // the album, unless it fits beside the short facts.
    readonly property int apartBy: !T.tight && need([singers, record, released, length], 30) <= width ? 30 : 20
    readonly property bool narrow: need([singers, record, released, length], apartBy) > width
    readonly property bool apart: narrow && need([record, released, length], 14) > width
    // Some space follows every fact, even the last one, before the rest of the line.
    function need(facts, spacing) {
        return facts.filter(fact => fact.known).reduce((sum, fact) => sum + fact.natural + spacing, 0);
    }
    columns: narrow ? 4 : 5
    columnSpacing: narrow ? 14 : apartBy
    rowSpacing: T.tight ? 6 : 10

    component Spec: Item {
        id: spec
        property string label
        // The page hides in fullscreen, and its lines must not move then.
        property bool known: true
        default property alias value: line.data
        visible: known
        Layout.minimumWidth: 0
        Layout.alignment: Qt.AlignTop
        // The width of the whole value.
        property int natural: implicitWidth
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

    // Several names wrap where even one line is too short for them.
    Spec {
        id: singers
        objectName: "songArtists"
        known: specs.artists.length > 0 || !!specs.entry.artist
        label: specs.artists.length > 1 ? qsTr("Artists") : qsTr("Artist")
        Layout.columnSpan: specs.narrow ? 4 : 1
        Layout.fillWidth: true
        Layout.preferredWidth: natural
        Layout.maximumWidth: natural
        Layout.minimumWidth: Math.min(natural, 90)
        // The separators and the icon of the last name take a little more than the plain text.
        natural: Math.ceil(names.advanceWidth) + 3 * specs.artists.length + 12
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
        known: !!specs.entry.album?.title
        label: qsTr("Album")
        Layout.columnSpan: specs.apart ? 4 : 1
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
        known: !!year.text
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
        known: specs.entry.duration > 0
        label: qsTr("Length")
        Value {
            objectName: "songLength"
            text: T.clock(specs.entry.duration)
        }
    }
    // The rest of the line. The facts stay together.
    Item { Layout.fillWidth: true }
}
