import QtQuick
import QtQuick.Controls

// An artist: a round picture and a name. The picture grows inside its circle under the pointer.
MediaCard {
    id: card
    property int nameSize: T.body
    property int nameMargin: 9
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
        font.weight: Font.Medium
        ToolTip.visible: truncated && nameHover.hovered
        ToolTip.text: text
        ToolTip.delay: T.tooltipDelay
        HoverHandler { id: nameHover }
    }
}
