import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The artists of an entry and its album, on one line. Names stay whole in their order. When the room
// ends, the name there is cut and the next ones are left out.
RowLayout {
    id: credits
    property QtObject colors: T
    required property var entry
    property string fallback: ""
    property bool showArtists: true
    property bool showAlbum: false
    // Two lines suit a single name.
    property int lines: 1
    property int fontSize: T.small
    property int weight: Font.Normal
    property color tint: colors.dim
    // Plain text after the credits, such as a year. The names come first, so it is left out unless
    // they stay whole.
    property string note: ""
    // Instead of the album, the version of the entry, such as "Live". It is left out where it could
    // not be read.
    property string version: ""
    property var artistCredits: entry.artists || []
    readonly property var artists: !showArtists ? [] : artistCredits.length ? artistCredits
        : [{title: entry.artist || fallback}].filter(artist => artist.title)
    readonly property var album: entry.album || ({})
    readonly property real room: width - (extra.visible ? extra.implicitWidth : 0)
    // A list can create the names of its rows in any order.
    property int created: 0
    function nameAt(index) {
        return created > 0 ? names.itemAt(index) : null;
    }
    spacing: 0
    // Whatever the names need now, the line can get shorter.
    Layout.minimumWidth: 0
    component PlainCredit: LabelText {
        id: plainText
        textFormat: Text.PlainText
        wrapMode: credits.lines > 1 ? Text.Wrap : Text.NoWrap
        maximumLineCount: credits.lines
        font.pixelSize: credits.fontSize
        font.weight: credits.weight
        color: credits.tint
        HoverHandler { id: plainHover }
        ToolTip.visible: plainText.truncated && plainHover.hovered
        ToolTip.text: plainText.text
        ToolTip.delay: T.tooltipDelay
    }
    component Credit: Loader {
        required property var reference
        property string prefix: ""
        property string suffix: ""
        property Item previous: null
        readonly property int natural: Math.ceil(implicitWidth)
        readonly property int before: previous ? previous.before + previous.natural : 0
        // A name without room takes no focus.
        enabled: width > 0
        Layout.fillWidth: true
        Layout.minimumWidth: Math.max(0, Math.min(natural, credits.room - before))
        Layout.preferredWidth: natural
        Layout.maximumWidth: natural
        sourceComponent: n.canBrowse && reference.key ? linked : plain
        Component {
            id: linked
            MediaLink {
                colors: credits.colors
                tint: credits.tint
                objectName: "mediaCredit"
                text: prefix + reference.title + suffix
                label: reference.title
                lines: credits.lines
                font.pixelSize: credits.fontSize
                font.weight: credits.weight
                onClicked: n.openLink(reference, credits.entry)
            }
        }
        Component {
            id: plain
            PlainCredit {
                text: prefix + reference.title + suffix
            }
        }
    }
    Repeater {
        id: names
        model: credits.artists
        delegate: Credit {
            required property var modelData
            required property int index
            reference: modelData
            suffix: index + 1 < credits.artists.length ? ", " : ""
            previous: credits.nameAt(index - 1)
        }
        onItemAdded: ++credits.created
    }
    Credit {
        id: last
        objectName: credits.showAlbum ? "albumCredit" : "versionCredit"
        active: !!reference.title
        visible: active && (credits.showAlbum || credits.room - before >= Math.min(natural, 48))
        reference: credits.showAlbum ? credits.album : ({title: credits.version})
        prefix: credits.artists.length ? "  ·  " : ""
        previous: credits.nameAt(credits.artists.length - 1)
    }
    PlainCredit {
        id: extra
        visible: !!credits.note && last.before + last.natural + Math.ceil(implicitWidth) <= credits.width
        text: "  ·  " + credits.note
    }
    Item {
        Layout.fillWidth: true
    }
}
