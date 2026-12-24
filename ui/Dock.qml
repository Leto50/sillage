import Sillage 1.0
import QtQuick

// The player: the song on the left, the progress above the transport in the middle, the volume and
// the outputs on the right.
Rectangle {
    id: dock
    height: T.dock
    radius: T.fixed ? 0 : T.playerRadius
    readonly property bool glass: !T.fixed && T.theme.blur && T.text.hslLightness > 0.8
        && GraphicsInfo.api !== GraphicsInfo.Software && GraphicsInfo.api !== GraphicsInfo.Unknown
        && GraphicsInfo.api !== GraphicsInfo.Null && pane.status !== ShaderEffect.Error
    color: glass ? "transparent" : T.surface
    border.color: T.line
    border.width: glass ? 0 : T.border
    DockGlass {
        id: pane
        visible: dock.glass
        page: stage
        host: dock.parent
        radius: dock.radius
    }
    // The page behind must not react through the empty parts of the player. Scrolling may.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        hoverEnabled: true
    }
    Item {
        id: controls
        objectName: "playerControls"
        anchors.fill: parent
        // With less room, the bar takes the whole width, above the three groups.
        readonly property bool roomy: width >= 1000
        readonly property int inset: roomy ? T.gap + 4 : 2 * T.gap
        readonly property int button: Math.min(T.row, Math.max(T.heading + 4, Math.floor(width / 20)))
        // Around the group in the middle.
        readonly property int air: roomy ? 2 * T.pad : T.pad
        readonly property int coverSize: roomy ? height - 2 * inset : T.row + T.gap
        // The middle of the line that holds the three groups.
        readonly property real line: roomy ? height / 2 : (progress.y + progress.height + height) / 2 - T.border

        DockSong {
            id: song
            objectName: "dockSong"
            x: controls.inset
            y: Math.round(controls.line - height / 2)
            width: controls.roomy ? Math.min(400, progress.x - controls.air - x)
                : tools.x - transport.width - 2 * controls.air - x
            height: controls.coverSize
            coverRadius: controls.roomy ? T.playerRadius - controls.inset : T.radius - 2
            button: controls.button
        }
        PlaybackProgress {
            id: progress
            x: Math.round((controls.width - width) / 2)
            y: controls.roomy ? Math.round((controls.height - height - transport.height - T.gap / 2) / 2) : T.gap
            width: controls.roomy ? Math.min(640, Math.round(controls.width * 0.38), controls.width - 652)
                : controls.width - 2 * controls.inset
            spread: !controls.roomy
        }
        Transport {
            id: transport
            x: controls.roomy ? Math.round((controls.width - width) / 2) : song.x + song.width + controls.air
            y: Math.round(controls.roomy ? progress.y + progress.height + T.gap / 2 : controls.line - height / 2)
            buttonWidth: controls.button
            spacing: controls.roomy ? T.gap : 0
        }
        Row {
            id: tools
            anchors.right: parent.right
            anchors.rightMargin: controls.inset - T.gap / 2
            y: Math.round(controls.line - height / 2)
            VolumeControl {
                sliderWidth: controls.roomy ? T.dock + T.gap : Math.max(T.row, controls.width * 0.14 - T.margin)
            }
            Item {
                width: T.gap
                height: 1
            }
            ActionButton {
                id: speaker
                objectName: "dockOutputs"
                implicitWidth: controls.button
                visible: n.canOutput
                glyph: player.state.local ? "monitor" : "speaker"
                active: player.state.local || outputsMenu.visible && outputsMenu.button === speaker
                hint: player.state.device || qsTr("Audio output")
                onClicked: outputsMenu.openFor(speaker, dock)
                Connections {
                    target: n
                    enabled: speaker.visible
                    function onOutputWanted(start) {
                        outputsMenu.openFor(speaker, dock, start);
                    }
                }
            }
            GlassButton {
                fill: "transparent"
                implicitWidth: controls.button
                objectName: "enterImmersive"
                glyph: "expand"
                hint: qsTr("Fullscreen player (F11)")
                onClicked: win.enterImmersive()
            }
        }
    }
}
