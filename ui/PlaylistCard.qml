import QtQuick
import QtQuick.Layouts

// A playlist as a wide band: its name on a tint of its cover, and the cover itself on the right.
MediaCard {
    id: card
    objectName: "playlistCard"
    readonly property int inset: T.tight ? 15 : 26
    readonly property int corner: T.cardRadius + 2
    readonly property int nameSize: T.tight ? 18 : 23
    implicitHeight: T.bandHeight

    StationArt {
        anchors.fill: parent
        art: card.entry.art || ""
        form: StationArt.Band
        glyph: "list-music"
        radius: card.corner
        lit: card.revealed
        label: Qt.rect(words.x, words.y, Math.max(name.contentWidth, owner.contentWidth), words.height)
    }
    Column {
        id: words
        objectName: "playlistWords"
        x: card.inset
        // The text ends before the cover shows clearly.
        width: Math.round(card.width * 0.52) - x
        anchors.bottom: parent.bottom
        anchors.bottomMargin: T.tight ? 13 : 24
        spacing: T.tight ? 2 : 4
        LabelText {
            id: name
            objectName: "playlistName"
            width: parent.width
            text: card.entry.title || ""
            textFormat: Text.PlainText
            color: T.onDark.text
            wrapMode: Text.Wrap
            maximumLineCount: 2
            font.pixelSize: card.nameSize
            font.weight: Font.Bold
            font.letterSpacing: card.nameSize * -0.035
            lineHeightMode: Text.FixedHeight
            lineHeight: T.tight ? 21 : 27
        }
        LabelText {
            id: owner
            objectName: "playlistOwner"
            width: parent.width
            text: card.entry.artist || T.kind("playlist")
            textFormat: Text.PlainText
            color: T.onDark.text
            opacity: 0.9
            font.pixelSize: T.cardCredit
        }
    }
    Rectangle {
        anchors.fill: parent
        visible: card.visualFocus
        color: "transparent"
        radius: card.corner
        border.width: T.focusWidth
        border.color: card.colors.focusRing
    }
    RowLayout {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: T.gap
        spacing: T.gap
        GlassButton {
            property bool mediaTarget: true
            visible: n.canPlay && card.entry.playable !== false && (card.revealed || activeFocus)
            fill: T.onDark.text
            tint: T.onLight.text
            focusPolicy: Qt.TabFocus
            glyph: "play"
            hint: qsTr("Play now")
            onClicked: card.play()
        }
        MediaActions {
            entry: card.entry
            overArt: true
            reveal: card.revealed
        }
    }
}
