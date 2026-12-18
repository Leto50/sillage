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
    readonly property var details: n.withMediaDetails(n.now)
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
                objectName: "progressSlider"
                Layout.fillWidth: true
                enabled: n.canPlay && player.supports(Source.Seeking) && to > 0
                to: n.now.duration || 0
                value: n.demo ? 62 : player.position
                stepSize: 5
                // The standard bar stays until the source supplies an envelope for this track.
                envelope: T.theme.progressStyle === "waveform"
                    && analysis.waveformStatus === Analysis.Ready && analysis.waveformRevision >= 0
                    ? analysis.peaks(envelopeSlots) : []
                Accessible.name: qsTr("Playback position")
                Accessible.description: waveform
                    ? qsTr("Loudness waveform from %1").arg(analysis.waveformSource) : ""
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
                Layout.preferredWidth: Math.min(dock.width * 0.53,
                    dock.width - T.pad - dock.controlCount * T.row - dock.volumeWidth)
                height: T.track - T.gap
                color: T.hover
                radius: T.radius
                border.color: T.line
                border.width: T.border
                MediaContext { entry: n.now }
                RowLayout {
                    id: meta
                    anchors.fill: parent
                    anchors.margins: T.border * 4
                    spacing: T.gap
                    Cover {
                        visible: meta.width >= 190
                        width: T.row
                        art: n.now.art || ""
                        MouseArea {
                            anchors.fill: parent
                            enabled: !!n.now.key && (n.canPlay || n.canBrowse && !!dock.details.album?.key)
                            cursorShape: Qt.PointingHandCursor
                            onClicked: n.canBrowse && dock.details.album?.key
                                       ? n.open(dock.details.album) : n.cmd(Source.Toggle)
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.minimumWidth: 0
                        spacing: 0
                        Loader {
                            id: titleLoader
                            Layout.fillWidth: true
                            readonly property string title: player.state.waiting
                                ? (player.state.pending ? "Lecture en attente" : "Connexion à ce PC…")
                                : n.now.title || "Aucune lecture"
                            sourceComponent: n.now.key && n.canPlay && !player.state.waiting ? dockTitle : emptyTitle
                            Component {
                                id: dockTitle
                                MediaLink {
                                    text: titleLoader.title
                                    Accessible.role: Accessible.Button
                                    Accessible.name: qsTr("Toggle playback for %1").arg(text)
                                    tint: T.text
                                    font.pixelSize: T.body
                                    font.weight: Font.DemiBold
                                    onClicked: n.cmd(Source.Toggle)
                                }
                            }
                            Component {
                                id: emptyTitle
                                LabelText {
                                    text: titleLoader.title
                                    font.weight: Font.DemiBold
                                }
                            }
                        }
                        MediaCredits {
                            Layout.fillWidth: true
                            entry: player.state.waiting ? ({}) : dock.details
                            fallback: player.state.waiting ? "Démarrage de la sortie locale"
                                : (player.state.local ? "Ce PC" : player.state.device)
                                    || (n.canOutput ? "Sélectionner un lecteur" : sourceSession.status)
                            showAlbum: true
                        }
                    }
                    MediaActions {
                        entry: n.now
                        alwaysShowMenu: true
                    }
                    ActionButton {
                        objectName: "dockLyrics"
                        visible: n.canLyrics
                        glyph: "mic-vocal"
                        active: n.panel && n.lyricsPanel
                        hint: qsTr("Lyrics")
                        onClicked: n.showLyrics()
                    }
                    ActionButton {
                        visible: n.canQueue
                        glyph: "audio-lines"
                        hint: "File d’attente"
                        onClicked: n.showPanel(false)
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
                stepSize: 5
                Accessible.name: qsTr("Volume")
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
