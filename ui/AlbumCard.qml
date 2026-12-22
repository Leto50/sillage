import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Control {
    id: card
    property QtObject colors: T
    required property var entry
    // How many lines a long title and long credits may take.
    property int lines: 2
    readonly property bool mediaTarget: true
    readonly property bool person: entry.kind === "artist"
    signal clicked
    signal play
    padding: 0
    focusPolicy: n.canBrowse || context.enabled ? Qt.TabFocus : Qt.NoFocus
    Accessible.role: Accessible.Link
    Accessible.name: entry.title
    Accessible.description: T.kind(entry.kind)
    Accessible.onPressAction: card.clicked()
    Keys.onReturnPressed: card.clicked()
    Keys.onEnterPressed: card.clicked()
    Keys.onSpacePressed: card.clicked()
    Keys.forwardTo: [context]
    MouseArea {
        anchors.fill: parent
        enabled: n.canOpen(card.entry)
        cursorShape: Qt.PointingHandCursor
        onClicked: card.clicked()
    }
    MediaContext {
        id: context
        entry: card.entry
    }
    Cover {
        id: cover
        width: parent.width
        art: entry.art || ""
        round: card.person
        corner: T.cardRadius
        scale: hover.hovered ? T.coverScale : 1
        Behavior on scale {
            enabled: T.fast > 0
            NumberAnimation {
                duration: T.fast
                easing.type: T.curve
            }
        }
    }
    Rectangle {
        anchors.fill: cover
        visible: card.visualFocus
        color: "transparent"
        radius: cover.radius
        border.width: T.focusWidth
        border.color: card.colors.focusRing
    }
    LabelText {
        id: title
        color: card.colors.text
        anchors.top: cover.bottom
        anchors.topMargin: T.cardMargin
        width: parent.width
        text: entry.title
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
    // A round cover already tells an artist apart.
    MediaCredits {
        visible: !card.person
        colors: card.colors
        anchors.top: title.bottom
        width: parent.width
        entry: card.entry
        lines: card.lines
        fontSize: T.cardCredit
        fallback: T.kind(card.entry.kind)
    }
    HoverHandler {
        id: hover
        cursorShape: n.canOpen(card.entry) ? Qt.PointingHandCursor : undefined
    }
    RowLayout {
        anchors.right: cover.right
        anchors.bottom: cover.bottom
        anchors.margins: T.gap
        spacing: T.gap
        GlassButton {
            fill: T.overlay
            property bool mediaTarget: true
            visible: n.canPlay && card.entry.playable !== false
                && (hover.hovered || context.focusWithin || activeFocus)
            focusPolicy: Qt.TabFocus
            glyph: "play"
            hint: qsTr("Play now")
            onClicked: card.play()
        }
        MediaActions {
            entry: card.entry
            overArt: true
            reveal: hover.hovered || context.focusWithin
        }
    }
}
