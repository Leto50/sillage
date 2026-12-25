import QtQuick

// What the profile will show. Discord draws the final activity in its own way.
Rectangle {
    id: card
    objectName: "discordPreview"
    property QtObject colors: parent?.colors ?? T
    readonly property var shown: discord.preview
    implicitHeight: Math.max(lines.height, picture.visible ? picture.height : 0) + 28
    radius: 14
    color: T.well

    component Line: LabelText {
        width: parent.width
        visible: !!text
        textFormat: Text.PlainText
        color: card.colors.dim
        font.pixelSize: 13
    }
    Image {
        id: picture
        x: 14
        y: 14
        visible: !card.shown.hidden && card.shown.image !== "none"
        width: 66
        height: width
        source: card.shown.image === "track" && card.shown.art ? card.shown.art : "../assets/icon.svg"
        sourceSize: Qt.size(132, 132)
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        layer.enabled: status === Image.Ready && GraphicsInfo.api !== GraphicsInfo.Software
        layer.smooth: true
        layer.effect: ShaderEffect {
            fragmentShader: "qrc:/shaders/round.frag.qsb"
            property real radius: 9
            property real zoom: 1
            property vector2d extent: Qt.vector2d(picture.width, picture.height)
        }
    }
    Column {
        id: lines
        x: picture.visible ? picture.x + picture.width + 14 : 14
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width - x - 14
        spacing: 1
        Line {
            text: card.shown.hidden ? "" : qsTr("Listening to Sillage")
        }
        Line {
            objectName: "discordPreviewHidden"
            visible: card.shown.hidden
            text: qsTr("Nothing is shown while paused.")
        }
        Line {
            objectName: "discordPreviewDetails"
            text: card.shown.details
            color: card.colors.text
            font.pixelSize: T.body
            font.weight: T.semibold
        }
        Line {
            objectName: "discordPreviewState"
            text: card.shown.state
        }
        Line {
            text: card.shown.album
        }
        Line {
            text: [card.shown.progress ? qsTr("With the playing time") : "", card.shown.button ? qsTr("With a link to the song") : ""]
                .filter(Boolean).join(" · ")
        }
    }
}
