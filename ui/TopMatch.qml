import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Control {
    id: card
    objectName: "topMatch"
    required property var entry
    readonly property bool mediaTarget: true
    signal clicked

    implicitHeight: content.implicitHeight + 2 * T.pad
    focusPolicy: Qt.TabFocus
    Accessible.role: entry.kind === "track" ? Accessible.Button : Accessible.Link
    Accessible.name: entry.title || ""
    Accessible.onPressAction: card.clicked()
    Keys.onReturnPressed: card.clicked()
    Keys.onEnterPressed: card.clicked()
    Keys.onSpacePressed: card.clicked()
    Keys.forwardTo: [context]
    background: Rectangle {
        radius: T.popupRadius
        color: Qt.alpha(T.text, hover.hovered ? 0.10 : 0.05)
        border.width: card.visualFocus ? T.focusWidth : 0
        border.color: T.focusRing
    }
    HoverHandler {
        id: hover
        cursorShape: Qt.PointingHandCursor
    }
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: card.clicked()
    }
    MediaContext {
        id: context
        entry: card.entry
    }
    RowLayout {
        id: content
        x: T.pad
        y: T.pad
        width: card.width - 2 * T.pad
        spacing: T.pad
        Cover {
            Layout.preferredWidth: T.dock + T.pad
            Layout.preferredHeight: Layout.preferredWidth
            art: card.entry.art || ""
            round: card.entry.kind === "artist"
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: T.gap / 2
            LabelText {
                objectName: "topMatchTitle"
                Layout.fillWidth: true
                text: card.entry.title || ""
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                maximumLineCount: 2
                font.pixelSize: T.heading
                font.weight: Font.Bold
            }
            MediaCredits {
                Layout.fillWidth: true
                entry: card.entry
                fontSize: T.body
                fallback: T.kind(card.entry.kind)
            }
            LabelText {
                visible: !!card.entry.artist || !!(card.entry.artists || []).length
                text: T.kind(card.entry.kind)
                color: T.dim
                font.pixelSize: T.small
            }
        }
        ActionButton {
            objectName: "topMatchPlay"
            property bool mediaTarget: true
            visible: n.canPlay
            focusPolicy: Qt.TabFocus
            pill: true
            primary: true
            glyph: "play"
            hint: qsTr("Play now")
            onClicked: n.play(card.entry, false, false)
        }
        MediaActions {
            entry: card.entry
            alwaysShowMenu: true
        }
    }
}
