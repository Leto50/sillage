import Sillage 1.0
import QtQuick
import QtQuick.Layouts

Rectangle {
    id: dock
    height: T.dock
    radius: T.fixed ? 0 : T.radius * 2
    readonly property bool frosted: T.theme.blur && (!T.fixed || effect.active)
        && GraphicsInfo.api !== GraphicsInfo.Software && GraphicsInfo.api !== GraphicsInfo.Unknown
        && GraphicsInfo.api !== GraphicsInfo.Null && glass.status !== ShaderEffect.Error
    color: frosted ? "transparent" : T.sheet
    border.color: T.glassEdge
    border.width: frosted ? 0 : T.border
    PlayerGlass {
        id: glass
        radius: dock.radius
        visible: dock.frosted
        page: stage
        host: dock.parent
        backdrop: effect
    }
    readonly property var details: n.withMediaDetails(n.now)
    readonly property int buttonWidth: Math.max(26, Math.min(T.row, Math.floor(width / 20)))
    readonly property real volumeWidth: Math.min(T.dock, Math.max(34, width * 0.13 - T.margin))
    readonly property bool wide: width >= 890
    readonly property real controlsHeight: height - 2 * T.gap - (wide ? 0 : T.pad)
    readonly property real middleWidth: wide ? Math.min(430, width - 2 * Math.max(utilities.implicitWidth + T.gap, 292))
                                             : transport.implicitWidth
    readonly property real middleX: Math.min((width - middleWidth) / 2,
                                             width - T.gap - utilities.implicitWidth - middleWidth)

    Item {
        x: T.gap
        y: T.gap
        width: dock.middleX - x
        height: dock.controlsHeight
        MediaContext { entry: n.now }
        Item {
            id: meta
            anchors.fill: parent
            anchors.margins: T.border * 4
            Cover {
                id: cover
                anchors.verticalCenter: parent.verticalCenter
                visible: meta.width >= 210
                width: dock.wide ? T.track : T.track - T.gap
                height: width
                art: n.now.art || ""
                MouseArea {
                    anchors.fill: parent
                    enabled: !!n.now.key && (n.canPlay || n.canBrowse && !!dock.details.album?.key)
                    cursorShape: Qt.PointingHandCursor
                    onClicked: n.canBrowse && dock.details.album?.key
                               ? n.open(dock.details.album) : n.cmd(Source.Toggle)
                }
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                x: cover.visible ? cover.width + T.gap : 0
                width: Math.max(0, actions.x - x - T.gap)
                Loader {
                    id: titleLoader
                    objectName: "dockTitle"
                    width: parent.width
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
                            font.pixelSize: T.body + (dock.wide ? 4 : 2)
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
                    width: parent.width
                    fontSize: dock.wide ? T.body : T.small
                    entry: player.state.waiting ? ({}) : dock.details
                    fallback: player.state.waiting ? "Démarrage de la sortie locale"
                        : (player.state.local ? "Ce PC" : player.state.device)
                            || (n.canOutput ? "Sélectionner un lecteur" : sourceSession.status)
                    showAlbum: dock.wide || width >= 160 || !entry.artist && !entry.artists?.length
                }
            }
            MediaActions {
                id: actions
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                entry: n.now
                alwaysShowMenu: true
            }
        }
    }
    Transport {
        id: transport
        objectName: "dockTransport"
        x: dock.middleX + (dock.middleWidth - width) / 2
        y: T.gap + (dock.controlsHeight - height - (dock.wide ? T.pad : 0)) / 2
        buttonWidth: dock.buttonWidth
        spacing: dock.wide ? T.gap : 0
    }
    RowLayout {
        id: utilities
        x: dock.width - width - T.gap
        y: T.gap + (dock.controlsHeight - height) / 2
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
            active: n.panel && !n.outputs && !n.lyricsPanel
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
    PlaybackProgress {
        x: dock.wide ? dock.middleX + T.gap : T.pad
        width: dock.wide ? dock.middleWidth - 2 * T.gap : dock.width - 2 * T.pad
        y: dock.height - height - T.gap
    }
}
