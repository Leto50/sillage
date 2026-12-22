import QtQuick
import QtQuick.Controls

// A cover with the name and the artist of what it opens. An artist has a round one, and a name only.
MediaCard {
    id: card
    // How many lines a long title and long credits may take.
    property int lines: 2
    // Instead of the credits, where every card has the same ones.
    property string note: ""
    readonly property bool person: entry.kind === "artist"
    CardCover {
        id: cover
        width: parent.width
        card: card
        round: card.person
    }
    LabelText {
        id: title
        color: card.colors.text
        anchors.top: cover.bottom
        anchors.topMargin: T.cardMargin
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
        visible: !card.person && !card.note
        colors: card.colors
        anchors.top: title.bottom
        width: parent.width
        entry: card.entry
        lines: card.lines
        fontSize: T.cardCredit
        fallback: T.kind(card.entry.kind)
    }
    LabelText {
        visible: !!card.note
        anchors.top: title.bottom
        width: parent.width
        text: card.note
        color: card.colors.dim
        font.pixelSize: T.cardCredit
    }
}
