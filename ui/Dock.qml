import Sillage 1.0
import QtQuick
import QtQuick.Layouts

Rectangle {
    id: dock
    height: T.dock
    radius: T.fixed ? 0 : T.radius * 1.7
    color: T.surface
    border.color: T.line
    border.width: T.border
    property int volume: n.demo ? n.volume : player.state.volume
    property int last: 65
    readonly property real volumeWidth: Math.min(T.dock, width * 0.13)
    readonly property int controlCount: 4 + Number(n.canShuffle) + Number(repeatButton.visible) + Number(n.canOutput)
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: T.gap
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: T.gap
            Layout.rightMargin: T.gap
            spacing: T.gap
            LabelText {
                text: T.clock(progress.pressed ? progress.value : n.demo ? 62 : player.position)
                font.pixelSize: T.small
                color: T.dim
            }
            Scrub {
                id: progress
                Layout.fillWidth: true
                enabled: n.canPlay && player.supports(Source.Seeking) && to > 0
                to: n.now.duration || 0
                value: n.demo ? 62 : player.position
                onCommit: number => n.cmd(Source.Seek, number)
            }
            LabelText {
                text: T.clock(n.now.duration)
                font.pixelSize: T.small
                color: T.dim
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 0
            ActionButton {
                visible: n.canShuffle
                glyph: "shuffle"
                active: player.state.shuffle
                hint: "Aléatoire"
                onClicked: n.cmd(Source.Shuffle, active ? 0 : 1)
            }
            ActionButton {
                enabled: n.canPlay
                glyph: "skip-back"
                hint: "Morceau précédent"
                onClicked: n.cmd(Source.Previous)
            }
            ActionButton {
                enabled: n.canPlay
                glyph: player.state.pending ? "pause" : !n.playing ? "play" : n.demo || player.state.canPause ? "pause" : "stop"
                size: T.heading + 4
                hint: player.state.pending ? "Annuler la lecture en attente" : n.playing ? (n.demo || player.state.canPause ? "Pause" : "Arrêter la lecture") : "Lecture"
                onClicked: n.cmd(Source.Toggle)
            }
            ActionButton {
                enabled: n.canPlay
                glyph: "skip-forward"
                hint: "Morceau suivant"
                onClicked: n.cmd(Source.Next)
            }
            ActionButton {
                id: repeatButton
                visible: n.canPlay && player.supports(Source.Repeating)
                glyph: player.state.repeat === 2 ? "repeat-1" : "repeat"
                active: player.state.repeat !== 0
                hint: "Répéter"
                onClicked: n.cmd(Source.RepeatMode, player.state.repeat === 1 ? 2 : active ? 0 : 1)
            }
            Item {
                Layout.fillWidth: true
            }
            Rectangle {
                Layout.preferredWidth: Math.min(390, dock.width * 0.42, dock.width - T.pad - dock.controlCount * T.row - dock.volumeWidth)
                height: T.track - T.gap
                color: T.hover
                radius: T.radius
                border.color: T.line
                border.width: T.border
                RowLayout {
                    id: meta
                    anchors.fill: parent
                    anchors.margins: T.border * 4
                    spacing: T.gap
                    Cover {
                        visible: meta.width >= 190
                        width: T.row
                        art: n.now.art || ""
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        LabelText {
                            Layout.fillWidth: true
                            text: player.state.waiting ? (player.state.pending ? "Lecture en attente" : "Connexion à ce PC…") : n.now.title || "Aucune lecture"
                            font.weight: Font.DemiBold
                            onTextChanged: if (T.slow > 0)
                                fade.restart()
                        }
                        LabelText {
                            Layout.fillWidth: true
                            text: player.state.waiting ? "Démarrage de la sortie locale" : n.now.artist || (player.state.local ? "Ce PC" : player.state.device) || (n.canOutput ? "Sélectionner un lecteur" : sourceSession.status)
                            color: T.dim
                            font.pixelSize: T.small
                        }
                    }
                    ActionButton {
                        visible: n.canQueue
                        glyph: "audio-lines"
                        hint: "File d’attente"
                        onClicked: n.showPanel(false)
                    }
                    NumberAnimation {
                        id: fade
                        target: meta
                        property: "opacity"
                        from: 0
                        to: 1
                        duration: T.slow
                        easing.type: T.curve
                    }
                    Connections {
                        target: T
                        function onSlowChanged() {
                            if (T.slow === 0 && fade.running)
                                fade.complete();
                        }
                    }
                }
            }
            Item {
                Layout.fillWidth: true
            }
            ActionButton {
                objectName: "volumeButton"
                glyph: dock.volume > 0 ? "volume-2" : "volume-x"
                enabled: n.canPlay && player.supports(Source.VolumeControl) && dock.volume >= 0
                hint: "Volume"
                onClicked: {
                    if (dock.volume > 0)
                        dock.last = dock.volume;
                    n.cmd(Source.Volume, dock.volume > 0 ? 0 : dock.last);
                }
            }
            Scrub {
                objectName: "volumeSlider"
                Layout.preferredWidth: dock.volumeWidth
                enabled: n.canPlay && player.supports(Source.VolumeControl) && dock.volume >= 0
                to: 100
                value: Math.max(0, dock.volume)
                onCommit: number => n.cmd(Source.Volume, number)
            }
            ActionButton {
                visible: n.canOutput
                glyph: player.state.local ? "monitor" : "speaker"
                active: player.state.local
                hint: player.state.device || "Lecteurs"
                onClicked: n.showPanel(true)
            }
        }
    }
}
