import Sillage 1.0
import QtQuick

// The player: the song on the left, the progress above the transport in the middle, the volume and
// the outputs on the right. It floats over the page on a glass of its own, or lies on the frame of
// the window, which the playing cover lights there.
Rectangle {
    id: dock
    height: T.dock
    radius: T.fixed ? 0 : T.playerRadius
    readonly property bool accelerated: GraphicsInfo.api !== GraphicsInfo.Software
        && GraphicsInfo.api !== GraphicsInfo.Unknown && GraphicsInfo.api !== GraphicsInfo.Null
    readonly property bool glass: !T.fixed && T.theme.blur && T.text.hslLightness > 0.8
        && accelerated && pane.status !== ShaderEffect.Error
    // Under a dark ink, the glass of the menus.
    readonly property bool milky: !T.fixed && T.theme.blur && T.pageLuminance > 0 && accelerated
    readonly property bool bare: glass || milky || T.fixed
    color: bare ? "transparent" : T.surface
    border.color: T.line
    border.width: bare ? 0 : T.border
    DockLight {
        objectName: "dockLight"
        anchors.fill: parent
        visible: T.fixed && dock.accelerated && status !== ShaderEffect.Error
        tones: columnArt.tones.player
    }
    DockGlass {
        id: pane
        visible: dock.glass
        page: stage
        host: dock.parent
        radius: dock.radius
    }
    Loader {
        anchors.fill: parent
        active: dock.milky
        sourceComponent: PopupGlass {
            objectName: "milkyGlass"
            source: stage
            holder: dock.parent
            radius: dock.radius
            // The player lies closer to the page than a menu.
            rise: 0.3
        }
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
        readonly property int inset: T.gap + 4
        // At both ends. A fixed player starts under the rows of navigation.
        readonly property int side: T.fixed ? T.railInset : inset
        readonly property int button: Math.min(T.row, Math.max(T.heading + 4, Math.floor(width / 20)))
        // Around the group in the middle.
        readonly property int air: roomy ? T.pad + T.gap : T.gap + 5
        readonly property int coverSize: roomy ? height - 2 * inset : T.row + T.gap
        // The middle of the line that holds the three groups.
        readonly property real line: roomy ? height / 2 : (progress.y + progress.height + height) / 2 - T.border

        DockSong {
            id: song
            objectName: "dockSong"
            x: controls.side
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
                : controls.width - 2 * controls.side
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
            anchors.rightMargin: controls.side - Math.round(T.gap / 2)
            y: Math.round(controls.line - height / 2)
            spacing: T.gap
            VolumeControl {
                sliderWidth: controls.roomy ? T.dock + T.gap : Math.max(T.row, controls.width * 0.14 - T.margin)
            }
            Row {
                spacing: T.apart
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
}
