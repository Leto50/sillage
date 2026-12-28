import QtQuick
import QtQuick.Controls

// A cover with the name and the artist of what it opens. An artist has a round one, and a name only.
MediaCard {
    id: card
    objectName: "albumCard"
    // How many lines a long title and long credits may take.
    property int lines: 2
    // Instead of the credits, where every card has the same ones.
    property string note: ""
    // On a library page, the year ends the line of the credits, and the light of the cover lies
    // behind both.
    property bool shelved: false
    readonly property alias cover: face.cover
    readonly property color soft: shelved && pointed ? colors.text : colors.dim
    readonly property bool person: entry.kind === "artist"
    readonly property string version: T.version(entry)
    CardCover {
        id: face
        width: parent.width
        card: card
        round: card.person
        radiant: card.shelved
    }
    LabelText {
        id: title
        color: card.colors.text
        anchors.top: face.bottom
        // Taller fallback fonts can use part of the gap above the title.
        anchors.topMargin: {
            const below = Math.max(credits.visible ? credits.height : 0,
                                   year.visible ? year.height : 0, noteText.visible ? noteText.height : 0);
            const room = card.height - face.height - title.height - below;
            return Math.max(0, Math.min(T.cardMargin, Math.floor(room)));
        }
        width: parent.width
        text: card.entry.title
        textFormat: Text.PlainText
        horizontalAlignment: card.person ? Text.AlignHCenter : Text.AlignLeft
        wrapMode: card.lines > 1 ? Text.Wrap : Text.NoWrap
        maximumLineCount: card.lines
        font.pixelSize: T.cardTitle
        font.weight: T.semibold
        font.letterSpacing: -0.25
        ToolTip.visible: truncated && titleHover.hovered
        ToolTip.text: text
        ToolTip.delay: T.tooltipDelay
        HoverHandler { id: titleHover }
    }
    MediaCredits {
        id: credits
        visible: !card.person && !card.note
        colors: card.colors
        tint: card.soft
        anchors.top: title.bottom
        width: parent.width - (year.visible ? year.width + 8 : 0)
        entry: card.entry
        lines: card.lines
        fontSize: T.cardCredit
        fallback: T.kind(card.entry.kind)
        version: card.version
    }
    LabelText {
        id: year
        visible: card.shelved && !card.note && !!text
        anchors.top: title.bottom
        anchors.right: parent.right
        text: card.entry.year ? String(card.entry.year) : ""
        color: card.soft
        font.pixelSize: T.cardCredit
    }
    LabelText {
        id: noteText
        objectName: "cardNote"
        visible: !!card.note
        anchors.top: title.bottom
        width: parent.width
        text: [card.note, card.version].filter(Boolean).join("  ·  ")
        textFormat: Text.PlainText
        color: card.soft
        font.pixelSize: T.cardCredit
        ToolTip.visible: truncated && noteHover.hovered
        ToolTip.text: text
        ToolTip.delay: T.tooltipDelay
        HoverHandler { id: noteHover }
    }
}
