import QtQuick

Item {
    id: card
    required property var entry
    signal clicked
    signal play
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
    LabelText {
        id: title
        anchors.top: cover.bottom
        anchors.topMargin: T.gap
        width: parent.width
        text: entry.title
        font.weight: Font.DemiBold
    }
    LabelText {
        anchors.top: title.bottom
        width: parent.width
        text: entry.artist || T.kind(entry.kind)
        color: T.dim
        font.pixelSize: T.small
    }
    HoverHandler {
        id: hover
        cursorShape: Qt.PointingHandCursor
    }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: mediaMenu.showFor(card.entry)
    }
    TapHandler {
        enabled: !quickPlay.hovered
        onTapped: card.clicked()
    }
    ActionButton {
        id: quickPlay
        anchors.right: cover.right
        anchors.bottom: cover.bottom
        anchors.margins: T.gap
        pill: true
        glyph: "play"
        opacity: hover.hovered ? 1 : 0
        visible: n.canPlay && opacity > 0
        Behavior on opacity {
            enabled: T.fast > 0
            NumberAnimation {
                duration: T.fast
                easing.type: T.curve
            }
        }
        onClicked: card.play()
    }
}
