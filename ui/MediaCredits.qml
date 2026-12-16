import QtQuick
import QtQuick.Layouts

RowLayout {
    id: credits
    required property var entry
    property string fallback: ""
    property bool showAlbum: false
    readonly property var artists: entry.artists || []
    readonly property var album: entry.album || ({})
    spacing: 0
    component Credit: Loader {
        required property var reference
        property string prefix: ""
        property string suffix: ""
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        Layout.maximumWidth: implicitWidth
        sourceComponent: n.canBrowse && reference.key ? linked : plain
        Component {
            id: linked
            MediaLink {
                objectName: "mediaCredit"
                text: prefix + reference.title + suffix
                label: reference.title
                onClicked: n.open(reference)
            }
        }
        Component {
            id: plain
            LabelText {
                text: prefix + reference.title + suffix
                textFormat: Text.PlainText
                font.pixelSize: T.small
                color: T.dim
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
    LabelText {
        visible: !credits.artists.length && !!text
        Layout.fillWidth: true
        Layout.maximumWidth: implicitWidth
        text: credits.entry.artist || credits.fallback
        textFormat: Text.PlainText
        font.pixelSize: T.small
        color: T.dim
    }
    Credit {
        objectName: "albumCredit"
        visible: credits.showAlbum && !!reference.title
        reference: credits.album
        prefix: credits.artists.length || credits.entry.artist || credits.fallback ? "  ·  " : ""
    }
    Item {
        Layout.fillWidth: true
    }
}
