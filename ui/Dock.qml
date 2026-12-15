import QtQuick
import QtQuick.Layouts

Rectangle {
    id: dock
    height: T.dock
    radius: T.radius * 1.7
    color: T.surface
    border.color: T.line
    property int volume: n.demo ? n.volume : player.state.volume
    property int last: 65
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
                enabled: to > 0
                to: n.now.duration || 0
                value: n.demo ? 62 : player.position
                onCommit: number => n.cmd("seek", number)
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
                visible: dock.width > 760
                glyph: "shuffle"
                active: player.state.shuffle
                hint: "Aléatoire"
                onClicked: n.cmd("shuffle", active ? 0 : 1)
            }
            ActionButton {
                glyph: "skip-back"
                hint: "Morceau précédent"
                onClicked: n.cmd("previous")
            }
            ActionButton {
                glyph: n.playing || player.state.pending ? "pause" : "play"
                size: T.heading + 4
                hint: player.state.pending ? "Annuler la lecture en attente" : n.playing ? "Pause" : "Lecture"
                onClicked: n.cmd("play_pause")
            }
            ActionButton {
                glyph: "skip-forward"
                hint: "Morceau suivant"
                onClicked: n.cmd("next")
            }
            ActionButton {
                visible: dock.width > 760
                glyph: player.state.repeat === "one" ? "repeat-1" : "repeat"
                active: ["one", "all"].includes(player.state.repeat)
                hint: "Répéter"
                onClicked: n.cmd("repeat", player.state.repeat === "all" ? 2 : active ? 0 : 1)
            }
            Item {
                Layout.fillWidth: true
            }
            Rectangle {
                Layout.preferredWidth: Math.min(390, dock.width * 0.42)
                height: T.track - T.gap
                color: T.shade
                radius: T.radius
                border.color: T.line
                RowLayout {
                    id: meta
                    anchors.fill: parent
                    anchors.margins: T.border * 4
                    spacing: T.gap
                    Cover {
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
                            onTextChanged: fade.restart()
                        }
                        LabelText {
                            Layout.fillWidth: true
                            text: player.state.waiting ? "Démarrage de Sendspin" : n.now.artist || (player.state.local ? "Ce PC" : player.state.device) || "Sélectionner un lecteur"
                            color: T.dim
                            font.pixelSize: T.small
                        }
                    }
                    ActionButton {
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
                    }
                }
            }
            Item {
                Layout.fillWidth: true
            }
            ActionButton {
                glyph: dock.volume > 0 ? "volume-2" : "volume-x"
                enabled: dock.volume >= 0
                hint: "Volume"
                onClicked: {
                    if (dock.volume > 0)
                        dock.last = dock.volume;
                    n.cmd("volume_set", dock.volume > 0 ? 0 : dock.last);
                }
            }
            Scrub {
                visible: dock.width > 600
                enabled: dock.volume >= 0
                to: 100
                value: Math.max(0, dock.volume)
                onCommit: number => n.cmd("volume_set", number)
            }
            ActionButton {
                glyph: player.state.local ? "monitor" : "speaker"
                active: player.state.local
                hint: player.state.device || "Lecteurs"
                onClicked: n.showPanel(true)
            }
        }
    }
}
