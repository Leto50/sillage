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
    readonly property var details: n.withMediaDetails(n.now)
    readonly property real volumeWidth: Math.min(T.dock, width * 0.16 - T.margin)
    readonly property int controlCount: 2 + Number(n.canOutput)
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: T.gap
        spacing: 0
        PlaybackProgress {}
        RowLayout {
            Layout.fillWidth: true
            spacing: 0
            Transport { id: transport }
            Item {
                Layout.fillWidth: true
            }
            Rectangle {
                Layout.preferredWidth: Math.min(dock.width * 0.53,
                    dock.width - 2 * T.pad - transport.implicitWidth - dock.controlCount * T.row - dock.volumeWidth)
                Layout.preferredHeight: T.track - T.gap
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
                        Layout.preferredWidth: T.row
                        Layout.preferredHeight: T.row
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
            VolumeControl {
                sliderWidth: dock.volumeWidth
                Layout.rightMargin: T.gap
            }
            ActionButton {
                visible: n.canOutput
                glyph: player.state.local ? "monitor" : "speaker"
                active: player.state.local
                hint: player.state.device || "Lecteurs"
                onClicked: n.showPanel(true)
            }
            ActionButton {
                objectName: "enterImmersive"
                glyph: "expand"
                hint: qsTr("Fullscreen player (F11)")
                onClicked: win.enterImmersive()
            }
        }
    }
}
