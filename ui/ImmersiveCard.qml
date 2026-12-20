import Sillage 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The current track and its controls over the fullscreen artwork. At rest only the title stays.
Rectangle {
    id: card
    required property bool open
    // The scene draws the glass under this card. Without a shader or blur it needs its own fill,
    // dense enough to hide sharp artwork.
    required property bool glass
    required property bool overArtwork
    readonly property bool choosing: outputs.visible
    readonly property bool busy: pointer.hovered || choosing
    readonly property int fullHeight: header.height + T.pad + buttons.implicitHeight + T.gap
    property real reveal: open ? 1 : 0
    Behavior on reveal { NumberAnimation { duration: T.slow; easing.type: T.curve } }
    readonly property int restingHeight: header.height + T.pad
    height: restingHeight + (fullHeight - restingHeight) * reveal
    clip: true
    radius: T.radius * 2
    color: glass ? "transparent" : Qt.rgba(0.05, 0.052, 0.06, overArtwork ? 0.9 : 0.3)
    border.width: glass ? 0 : T.border
    border.color: Qt.rgba(1, 1, 1, 0.16)
    HoverHandler { id: pointer }
    Keys.forwardTo: [context]
    MediaContext {
        id: context
        entry: n.now
    }

    RowLayout {
        id: header
        x: T.pad
        y: T.gap
        width: parent.width - 2 * T.pad
        height: T.track - T.gap
        spacing: T.gap
        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 0
            NumberAnimation on opacity {
                id: titleFade
                running: false
                from: 0.4
                to: 1
                duration: T.slow || T.fast
            }
            LabelText {
                Layout.fillWidth: true
                text: n.now.title || qsTr("Nothing playing")
                textFormat: Text.PlainText
                font.pixelSize: T.body + (card.width >= 450 ? 6 : 4)
                font.weight: Font.DemiBold
            }
            MediaCredits {
                Layout.fillWidth: true
                entry: n.withMediaDetails(n.now)
                showAlbum: true
                fontSize: T.body
            }
        }
        Row {
            // The last icon aligns with the end of the progress bar.
            Layout.rightMargin: (T.icon - T.row) / 2
            opacity: card.reveal
            ActionButton {
                readonly property var preference: n.preference(n.now, false)
                readonly property bool liked: preference === true
                objectName: "immersiveFavorite"
                visible: n.hasFavorites && preference !== undefined
                enabled: n.canSetPreference(n.now, false)
                glyph: liked ? "heart-filled" : "heart"
                tint: liked ? T.mark : T.text
                hint: liked ? qsTr("Remove from favorites") : qsTr("Add to favorites")
                onClicked: n.setPreference(n.now, false, !liked)
            }
            ActionButton {
                id: overflow
                objectName: "mediaOverflow"
                visible: mediaMenu.available(n.now)
                glyph: "ellipsis"
                hint: qsTr("Media actions")
                onClicked: mediaMenu.showFor(n.now, overflow)
            }
        }
    }
    ColumnLayout {
        id: buttons
        objectName: "immersiveControls"
        x: T.pad
        y: header.y + header.height + T.gap / 2
        width: parent.width - 2 * T.pad
        // The rows overlap where they are empty: the times are at the ends of the buttons, and the
        // buttons have room around their icons.
        spacing: -T.gap / 2
        opacity: card.reveal
        visible: opacity > 0
        PlaybackProgress { stacked: true }
        Transport {
            roomy: true
            Layout.alignment: Qt.AlignHCenter
        }
        RowLayout {
            Layout.fillWidth: true
            // The icons align with the ends of the progress bar.
            Layout.leftMargin: (T.icon - T.row) / 2
            Layout.rightMargin: (T.icon - T.row) / 2
            spacing: T.gap
            VolumeControl {
                visible: player.supports(Source.VolumeControl)
                stretched: true
                Layout.fillWidth: true
            }
            Item {
                visible: !player.supports(Source.VolumeControl)
                Layout.fillWidth: true
            }
            ActionButton {
                id: outputButton
                visible: n.canOutput
                glyph: player.state.local ? "monitor" : "speaker"
                hint: player.state.device || qsTr("Audio output")
                onClicked: outputs.open()
                Popup {
                    id: outputs
                    width: Math.min(320, card.width)
                    height: Math.min(330, card.parent.height * 0.5)
                    x: outputButton.width - width
                    y: -height - T.gap
                    modal: true
                    focus: true
                    padding: T.pad
                    background: Rectangle {
                        color: T.surface
                        border.color: T.line
                        radius: T.radius * 1.6
                    }
                    contentItem: OutputList { onSelected: outputs.close() }
                }
            }
        }
    }
    function trackChanged() {
        if (T.fast)
            titleFade.restart();
    }
}
