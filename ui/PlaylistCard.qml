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
        id: art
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
        // As wide as the longest word of the name.
        LabelText {
            id: word
            visible: false
            width: 1
            text: name.text
            textFormat: Text.PlainText
            elide: Text.ElideNone
            wrapMode: Text.WordWrap
            font.pixelSize: card.nameSize
            font.weight: Font.Bold
            font.letterSpacing: card.nameSize * -0.035
        }
        LabelText {
            id: name
            objectName: "playlistName"
            width: parent.width
            text: card.entry.title || ""
            textFormat: Text.PlainText
            color: T.onDark.text
            wrapMode: Text.Wrap
            maximumLineCount: 2
            // A word that is too long gets smaller first, and breaks last.
            font.pixelSize: Math.max(Math.round(card.nameSize * 0.7), Math.min(card.nameSize,
                Math.floor(card.nameSize * width / Math.max(1, word.contentWidth))))
            font.weight: Font.Bold
            font.letterSpacing: word.font.letterSpacing
            lineHeightMode: Text.FixedHeight
            lineHeight: Math.round(font.pixelSize * 1.17)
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
        PlayButton {
            entry: card.entry
            revealed: card.revealed
            fill: T.onDark.text
            tint: T.onLight.text
        }
        CoverMenu {
            entry: card.entry
            below: art
            revealed: card.revealed
        }
    }
}
