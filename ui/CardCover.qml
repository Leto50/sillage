import QtQuick
import QtQuick.Layouts

// The cover of a card. It plays or shows a menu at once while the pointer or the keyboard is there.
Item {
    id: face
    required property MediaCard card
    property bool round: false
    property bool radiant: false
    readonly property alias radius: cover.radius
    readonly property alias cover: cover
    height: width
    Cover {
        id: cover
        width: parent.width
        art: face.card.entry.art || ""
        round: face.round
        radiant: face.radiant
        corner: T.cardRadius
        scale: face.card.pointed ? T.coverScale : 1
        Behavior on scale {
            enabled: T.fast > 0
            NumberAnimation {
                duration: T.fast
                easing.type: T.curve
            }
        }
    }
    Rectangle {
        anchors.fill: parent
        visible: face.card.visualFocus
        color: "transparent"
        radius: cover.radius
        border.width: T.focusWidth
        border.color: face.card.colors.focusRing
    }
    RowLayout {
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: T.gap
        spacing: T.gap
        GlassButton {
            fill: T.overlay
            property bool mediaTarget: true
            visible: n.canPlay && face.card.entry.playable !== false && (face.card.revealed || activeFocus)
            focusPolicy: Qt.TabFocus
            glyph: "play"
            hint: qsTr("Play now")
            onClicked: face.card.play()
        }
        MediaActions {
            entry: face.card.entry
            overArt: true
            reveal: face.card.revealed
        }
    }
}
