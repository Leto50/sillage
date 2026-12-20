import Sillage 1.0
import QtQuick
import QtQuick.Layouts

Rectangle {
    id: dock
    height: T.dock
    radius: T.fixed ? 0 : T.radius * 2
    color: T.fixed ? T.surface : Qt.tint(T.bg, Qt.alpha(T.surface, 0.72))
    border.color: T.hairline
    border.width: T.border
    readonly property var details: n.withMediaDetails(n.now)
    readonly property int buttonWidth: Math.max(26, Math.min(T.row, Math.floor(width / 20)))
    readonly property real volumeWidth: Math.min(T.dock, Math.max(34, width * 0.13 - T.margin))
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: T.gap
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            spacing: 0
            Item {
                // Both wings have equal space until the utilities need more than half.
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.preferredWidth: utilities.implicitWidth
                Layout.fillHeight: true
                MediaContext { entry: n.now }
                RowLayout {
                    id: meta
                    anchors.fill: parent
                    anchors.margins: T.border * 4
                    spacing: T.gap
                    Cover {
                        visible: meta.width >= 210
                        Layout.preferredWidth: T.track - T.gap
                        Layout.preferredHeight: T.track - T.gap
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
                            objectName: "dockTitle"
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
                                    font.pixelSize: T.body + 2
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
                            showAlbum: width >= 160 || !entry.artist && !entry.artists?.length
                        }
                    }
                    MediaActions {
                        entry: n.now
                        alwaysShowMenu: true
                    }
                }
            }
            Transport {
                id: transport
                objectName: "dockTransport"
                buttonWidth: dock.buttonWidth
            }
            Item {
                Layout.fillWidth: true
                Layout.preferredWidth: utilities.implicitWidth
                Layout.minimumWidth: utilities.implicitWidth
                Layout.fillHeight: true
                RowLayout {
                    id: utilities
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 0
                    ActionButton {
                        implicitWidth: dock.buttonWidth
                        objectName: "dockLyrics"
                        visible: n.canLyrics
                        glyph: "mic-vocal"
                        active: n.panel && n.lyricsPanel
                        hint: qsTr("Lyrics")
                        onClicked: n.showLyrics()
                    }
                    ActionButton {
                        implicitWidth: dock.buttonWidth
                        visible: n.canQueue
                        glyph: "audio-lines"
                        hint: "File d’attente"
                        onClicked: n.showPanel(false)
                    }
                    VolumeControl {
                        sliderWidth: dock.volumeWidth
                        Layout.rightMargin: T.gap
                    }
                    ActionButton {
                        implicitWidth: dock.buttonWidth
                        visible: n.canOutput
                        glyph: player.state.local ? "monitor" : "speaker"
                        active: player.state.local
                        hint: player.state.device || "Lecteurs"
                        onClicked: n.showPanel(true)
                    }
                    ActionButton {
                        objectName: "enterImmersive"
                        implicitWidth: dock.buttonWidth
                        glyph: "expand"
                        hint: qsTr("Fullscreen player (F11)")
                        onClicked: win.enterImmersive()
                    }
                }
            }
        }
        PlaybackProgress {}
    }
}
