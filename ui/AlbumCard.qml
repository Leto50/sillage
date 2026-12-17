import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Control {
    id: card
    required property var entry
    readonly property bool mediaTarget: true
    signal clicked
    signal play
    padding: 0
    focusPolicy: n.canBrowse ? Qt.TabFocus : Qt.NoFocus
    Accessible.role: Accessible.Link
    Accessible.name: entry.title
    Accessible.onPressAction: card.clicked()
    Keys.onReturnPressed: card.clicked()
    Keys.onEnterPressed: card.clicked()
    Keys.onSpacePressed: card.clicked()
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Menu || (event.key === Qt.Key_F10 && event.modifiers === Qt.ShiftModifier)) {
            event.accepted = true;
            mediaMenu.showFor(entry, card);
        }
    }
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: card.clicked()
    }
    MediaContext { entry: card.entry }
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
        radius: T.radius
        border.width: T.border
        border.color: T.focusRing
    }
    LabelText {
        id: title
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
        anchors.top: title.bottom
        width: parent.width
        entry: card.entry
        lines: 2
        fallback: T.kind(card.entry.kind)
    }
    HoverHandler {
        id: hover
        cursorShape: Qt.PointingHandCursor
    }
    RowLayout {
        anchors.right: cover.right
        anchors.bottom: cover.bottom
        anchors.margins: T.gap
        spacing: T.gap
        ActionButton {
            property bool mediaTarget: true
            visible: n.canPlay
            pill: true
            glyph: "play"
            hint: qsTr("Play now")
            opacity: hover.hovered || hovered || activeFocus || card.visualFocus ? 1 : 0
            onClicked: card.play()
        }
        MediaActions {
            entry: card.entry
            reveal: hover.hovered || card.visualFocus
        }
    }
}
