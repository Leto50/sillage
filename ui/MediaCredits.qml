import QtQuick
import QtQuick.Controls

// The artists of an entry and its album, on one line. Names stay whole in their order, and the one
// where the room ends is cut. When too little of it could be read, it is left out with the next
// ones, and dots follow the last name that shows.
Item {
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
    // Instead of the album, the version of the entry, such as "Live".
    property string version: ""
    property var artistCredits: entry.artists || []
    readonly property var artists: !showArtists ? [] : artistCredits.length ? artistCredits
        : [{title: entry.artist || fallback}].filter(artist => artist.title)
    readonly property var album: entry.album || ({})
    // Less of a name could not be read.
    readonly property int least: 48
    readonly property bool artistsFit: last.before <= width
    // The tooltip of a name lists the artists when one is left out.
    readonly property string everyone: !last.previous || last.previous.shown ? ""
        : artists.map(artist => artist.title).join(", ")
    // A list can create the names of its rows in any order.
    property int created: 0
    function nameAt(index) {
        return created > 0 ? names.itemAt(index) : null;
    }
    implicitWidth: last.before + last.natural
    implicitHeight: last.tallest
    component Words: LabelText {
        font.pixelSize: credits.fontSize
        font.weight: credits.weight
        color: credits.tint
    }
    component Credit: Loader {
        id: credit
        required property var reference
        // What stands before the name. It is not part of its link.
        property string prefix: ""
        property Item previous: null
        property Item next: null
        // Another artist comes after this one.
        property bool followed: false
        readonly property string words: reference.title
            + (!followed ? "" : next && !next.shown ? "…" : ",")
        // A name keeps its place whether a comma or dots follow it.
        readonly property int natural: followed ? Math.ceil(sign.implicitWidth)
            : item ? lead + Math.ceil((item as Item).implicitWidth) : 0
        readonly property int lead: prefix ? Math.ceil(sign.implicitWidth) : 0
        readonly property int before: previous ? previous.before + previous.natural : 0
        // An empty loader keeps the height that it had.
        readonly property real tallest: Math.max(active * implicitHeight, previous ? previous.tallest : 0)
        readonly property real room: Math.max(0, credits.width - before)
        // Dots are wider than a comma, and a short name has no letter to give up for them.
        readonly property real needed: Math.min(credits.least,
            natural + (followed && !credits.artistsFit ? credits.fontSize / 2 : 0))
        readonly property bool shown: !previous || previous.whole && room >= needed
        readonly property bool whole: shown && room >= natural
        x: before + lead
        visible: shown
        // Hidden, it would keep the keyboard.
        enabled: shown
        anchors.verticalCenter: parent.verticalCenter
        sourceComponent: n.canBrowse && reference.key ? linked : plain
        // The prefix, on the line of the name, or the name and its comma to measure them.
        Words {
            id: sign
            x: -credit.lead
            y: credit.item ? (credit.item as Item).baselineOffset - baselineOffset : 0
            visible: !!credit.prefix
            text: credit.followed ? credit.reference.title + ", " : credit.prefix
        }
        Component {
            id: linked
            MediaLink {
                width: Math.min(implicitWidth, credit.room - credit.lead)
                colors: credits.colors
                tint: credits.tint
                objectName: "mediaCredit"
                text: credit.words
                label: credit.reference.title
                lines: credits.lines
                font.pixelSize: credits.fontSize
                font.weight: credits.weight
                ToolTip.visible: hovered && (contentItem.truncated || !!credits.everyone)
                ToolTip.text: credits.everyone || label
                onClicked: n.openLink(credit.reference, credits.entry)
            }
        }
        Component {
            id: plain
            Words {
                width: Math.min(Math.ceil(implicitWidth), credit.room - credit.lead)
                text: credit.words
                wrapMode: credits.lines > 1 ? Text.Wrap : Text.NoWrap
                maximumLineCount: credits.lines
                HoverHandler { id: hover }
                ToolTip.visible: hover.hovered && (truncated || !!credits.everyone)
                ToolTip.text: credits.everyone || credit.reference.title
                ToolTip.delay: T.tooltipDelay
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
            followed: index + 1 < credits.artists.length
            previous: credits.nameAt(index - 1)
            next: credits.nameAt(index + 1)
        }
        onItemAdded: ++credits.created
    }
    Credit {
        id: last
        objectName: credits.showAlbum ? "albumCredit" : "versionCredit"
        active: !!reference.title
        reference: credits.showAlbum ? credits.album : ({title: credits.version})
        prefix: active && credits.artists.length ? "  ·  " : ""
        previous: credits.nameAt(credits.artists.length - 1)
    }
    Words {
        x: last.before + last.natural
        anchors.verticalCenter: parent.verticalCenter
        visible: !!credits.note && last.whole && x + implicitWidth <= credits.width
        text: "  ·  " + credits.note
    }
}
