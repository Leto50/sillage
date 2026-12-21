import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Control {
    id: card
    property QtObject colors: T
    required property var entry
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
    Cover {
        id: cover
        width: parent.width
        art: entry.art || ""
        round: entry.kind === "artist"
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
        anchors.topMargin: T.gap
        width: parent.width
        text: entry.title
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        maximumLineCount: 2
        font.weight: Font.DemiBold
        ToolTip.visible: truncated && titleHover.hovered
        ToolTip.text: text
        ToolTip.delay: T.tooltipDelay
        HoverHandler { id: titleHover }
    }
    MediaCredits {
        colors: card.colors
        anchors.top: title.bottom
        width: parent.width
        entry: card.entry
        lines: 2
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
