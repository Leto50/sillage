import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

RowLayout {
    id: credits
    property QtObject colors: T
    required property var entry
    property string fallback: ""
    property bool showArtists: true
    property bool showAlbum: false
    property int lines: 1
    property int fontSize: T.small
    property int weight: Font.Normal
    property color tint: colors.dim
    // Plain text after the credits, such as a year.
    property string note: ""
    property var artistCredits: entry.artists || []
    readonly property var artists: showArtists ? artistCredits : []
    readonly property var album: entry.album || ({})
    spacing: 0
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
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.maximumWidth: Math.ceil(implicitWidth)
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
        model: credits.artists
        delegate: Credit {
            required property var modelData
            required property int index
            reference: modelData
            suffix: index + 1 < credits.artists.length ? ", " : ""
        }
    }
    PlainCredit {
        visible: credits.showArtists && !credits.artists.length && !!text
        Layout.fillWidth: true
        Layout.maximumWidth: Math.ceil(implicitWidth)
        text: credits.entry.artist || credits.fallback
    }
    Credit {
        objectName: "albumCredit"
        visible: credits.showAlbum && !!reference.title
        reference: credits.album
        prefix: credits.showArtists && (credits.artists.length || credits.entry.artist || credits.fallback) ? "  ·  " : ""
    }
    PlainCredit {
        visible: !!credits.note
        text: "  ·  " + credits.note
    }
    Item {
        Layout.fillWidth: true
    }
}
