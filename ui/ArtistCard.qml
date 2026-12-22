import QtQuick
import QtQuick.Controls

// An artist: a round picture and a name. The picture grows inside its circle under the pointer.
MediaCard {
    id: card
    // On a library page, the card is larger, gives light and plays the artist.
    property bool shelved: false
    readonly property alias cover: picture.cover
    readonly property int nameSize: !shelved ? T.body : T.tight ? 14 : 16
    readonly property int nameMargin: !shelved ? 9 : T.tight ? 8 : 13
    readonly property int nameHeight: Math.ceil(nameSize * 1.37)
    implicitHeight: width + nameMargin + nameHeight
    Portrait {
        id: picture
        width: parent.width
        height: width
        colors: card.colors
        round: true
        name: card.entry.title || ""
        art: card.entry.art || ""
        radiant: card.shelved
        zoom: card.pointed && T.fullMotion ? 1.04 : 1
        Behavior on zoom {
            enabled: T.fullMotion
            NumberAnimation {
                duration: T.slow
                easing.type: T.curve
            }
        }
    }
    Rectangle {
        anchors.fill: picture
        visible: card.visualFocus
        color: "transparent"
        radius: width / 2
        border.width: T.focusWidth
        border.color: card.colors.focusRing
    }
    GlassButton {
        property bool mediaTarget: true
        visible: card.shelved && n.canPlay && card.entry.playable !== false && (card.revealed || activeFocus)
        anchors.horizontalCenter: picture.horizontalCenter
        anchors.bottom: picture.bottom
        anchors.bottomMargin: T.gap
        fill: T.overlay
        focusPolicy: Qt.TabFocus
        glyph: "play"
        hint: qsTr("Play now")
        onClicked: card.play()
    }
    LabelText {
        anchors.top: picture.bottom
        anchors.topMargin: card.nameMargin
        width: parent.width
        height: card.nameHeight
        text: card.entry.title || ""
        textFormat: Text.PlainText
        horizontalAlignment: Text.AlignHCenter
        color: card.colors.text
        font.pixelSize: card.nameSize
        font.weight: card.shelved ? T.semibold : Font.Medium
        font.letterSpacing: card.shelved ? -0.25 : 0
        ToolTip.visible: truncated && nameHover.hovered
        ToolTip.text: text
        ToolTip.delay: T.tooltipDelay
        HoverHandler { id: nameHover }
    }
}
