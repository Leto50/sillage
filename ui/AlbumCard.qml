import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Control {
    id: card
    required property var entry
    property bool featured: false
    readonly property bool mediaTarget: true
    signal clicked
    signal play
    padding: 0
    focusPolicy: n.canBrowse || context.enabled ? Qt.TabFocus : Qt.NoFocus
    Accessible.role: Accessible.Link
    Accessible.name: entry.title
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
    background: Rectangle {
        visible: card.featured
        radius: T.radius * 2
        color: T.bg
        border.width: T.border
        border.color: hover.hovered ? T.line : T.hairline
    }
    Loader {
        id: cover
        width: card.width
        height: card.featured ? card.height : width
        sourceComponent: card.featured ? panorama : square
        scale: !card.featured && hover.hovered ? T.coverScale : 1
        Behavior on scale {
            enabled: T.fast > 0
            NumberAnimation {
                duration: T.fast
                easing.type: T.curve
            }
        }
        Component {
            id: panorama
            Portrait { art: card.entry.art || "" }
        }
        Component {
            id: square
            Cover {
                art: card.entry.art || ""
                round: card.entry.kind === "artist"
            }
        }
    }
    Rectangle {
        anchors.fill: card.featured ? card : cover
        visible: card.visualFocus
        color: "transparent"
        radius: card.featured ? T.radius * 2 : card.entry.kind === "artist" ? width / 2 : T.radius
        border.width: T.focusWidth
        border.color: T.focusRing
    }
    LabelText {
        id: title
        x: card.featured ? cover.height + T.gap : 0
        y: card.featured ? Math.max(T.gap, (card.height - height - T.row - T.body - T.pad * 2) / 2) : cover.height + T.gap
        width: parent.width - x - (card.featured ? T.pad : 0)
        font.pixelSize: card.featured ? Math.min(T.heading + 4, Math.max(T.body + 2, card.width / 21)) : T.body
        text: entry.title
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        maximumLineCount: 2
        font.weight: card.featured ? Font.Bold : Font.DemiBold
        ToolTip.visible: truncated && titleHover.hovered
        ToolTip.text: text
        ToolTip.delay: T.tooltipDelay
        HoverHandler { id: titleHover }
    }
    MediaCredits {
        id: credits
        anchors.top: title.bottom
        anchors.topMargin: card.featured ? T.gap / 2 : 0
        x: title.x
        width: title.width
        fontSize: card.featured ? T.body : T.small
        entry: card.entry
        lines: card.featured ? 1 : 2
        fallback: T.kind(card.entry.kind)
    }
    HoverHandler {
        id: hover
        cursorShape: n.canOpen(card.entry) ? Qt.PointingHandCursor : undefined
    }
    RowLayout {
        anchors.right: card.featured ? undefined : parent.right
        anchors.left: card.featured ? title.left : undefined
        anchors.bottom: card.featured ? undefined : cover.bottom
        anchors.top: card.featured ? credits.bottom : undefined
        anchors.topMargin: T.pad
        anchors.rightMargin: T.gap
        anchors.bottomMargin: T.gap
        spacing: T.gap
        ActionButton {
            property bool mediaTarget: true
            visible: n.canPlay && card.entry.playable !== false
                && (card.featured || hover.hovered || context.focusWithin || activeFocus)
            focusPolicy: Qt.TabFocus
            pill: true
            primary: card.featured
            glyph: "play"
            hint: qsTr("Play now")
            onClicked: card.play()
        }
        MediaActions {
            entry: card.entry
            alwaysShowMenu: card.featured
            reveal: hover.hovered || context.focusWithin
        }
    }
}
