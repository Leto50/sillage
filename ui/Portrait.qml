import QtQuick

// The picture of a page or of a card. An artist is round, and shows initials without a picture.
Item {
    id: portrait
    property QtObject colors: T
    property string art: ""
    property string name: ""
    property bool round: false
    property int corner: T.cardRadius
    property real zoom: 1
    property bool radiant: false
    property int pixels: T.pixels(width)
    // There is none behind initials.
    readonly property Cover cover: picture.item
    readonly property string initials: name.trim().split(/\s+/).slice(0, 2)
        .map(word => Array.from(word)[0] || "").join("").toUpperCase()

    Loader {
        anchors.fill: parent
        active: portrait.round && !portrait.art
        sourceComponent: Rectangle {
            radius: width / 2
            border.width: T.border
            border.color: Qt.alpha(portrait.colors.text, 0.15)
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.alpha("#ffffff", T.pageLuminance > 0 ? 0.85 : 0.15) }
                GradientStop { position: 0.6; color: Qt.alpha("#ffffff", T.pageLuminance > 0 ? 0.55 : 0.05) }
                GradientStop { position: 1; color: Qt.alpha("#ffffff", T.pageLuminance > 0 ? 0.6 : 0.1) }
            }
            LabelText {
                readonly property int edge: Math.max(T.small, Math.round(portrait.width * 0.31))
                anchors.centerIn: parent
                text: portrait.initials
                textFormat: Text.PlainText
                color: portrait.colors.dim
                font.pixelSize: edge
                font.weight: T.semibold
                font.letterSpacing: edge * -0.02
            }
        }
    }
    Loader {
        id: picture
        anchors.fill: parent
        active: !portrait.round || !!portrait.art
        sourceComponent: Cover {
            width: portrait.width
            art: portrait.art
            round: portrait.round
            corner: portrait.corner
            zoom: portrait.zoom
            radiant: portrait.radiant
            pixels: portrait.pixels
            outline: Qt.alpha(T.pageLuminance > 0 ? "#000000" : "#ffffff", T.pageLuminance > 0 ? 0.11 : 0.17)
        }
    }
}
