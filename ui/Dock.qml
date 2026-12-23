import Sillage 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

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
    readonly property int button: Math.min(T.row, Math.max(T.heading + 4, Math.floor(width / 20)))
    readonly property string trackKey: n.now.key || ""
    onTrackKeyChanged: if (visible && T.fast) titleFade.restart()
    readonly property var details: n.withMediaDetails(n.now)
    // The song has a page of its own. A station has none.
    readonly property bool documented: n.canShowTrack && !!n.now.key && n.now.kind === "track"
    readonly property real volumeWidth: Math.min(T.dock, Math.max(T.row, width * 0.14 - T.margin))
    readonly property int controlCount: 1 + Number(n.canOutput)
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: T.gap
        spacing: 0
        PlaybackProgress {}
        RowLayout {
            Layout.fillWidth: true
            spacing: 0
            Transport {
                id: transport
                buttonWidth: dock.button
                spacing: dock.width >= 950 ? T.gap : 0
            }
            Item {
                Layout.fillWidth: true
            }
            Item {
                Layout.preferredWidth: Math.min(dock.width * 0.53,
                    dock.width - 2 * T.pad - transport.implicitWidth - dock.controlCount * dock.button - volume.implicitWidth)
                Layout.preferredHeight: T.track - T.gap
                MediaContext { entry: n.now }
                RowLayout {
                    id: meta
                    anchors.fill: parent
                    anchors.margins: T.border * 4
                    spacing: meta.width < 200 ? 0 : T.gap
                    Cover {
                        visible: meta.width >= 200
                        Layout.preferredWidth: T.row
                        Layout.preferredHeight: T.row
                        art: n.now.art || ""
                        MouseArea {
                            anchors.fill: parent
                            readonly property bool recorded: n.canBrowse && !!dock.details.album?.key
                            enabled: recorded || dock.documented
                            cursorShape: Qt.PointingHandCursor
                            onClicked: recorded ? n.openLink(dock.details.album, dock.details) : n.showTrack(dock.details)
                        }
                    }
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
                        Loader {
                            id: titleLoader
                            objectName: "dockTitle"
                            Layout.fillWidth: true
                            readonly property string title: player.state.waiting
                                ? (player.state.pending ? "Lecture en attente" : "Connexion à ce PC…")
                                : n.now.title || "Aucune lecture"
                            sourceComponent: dock.documented && !player.state.waiting ? dockTitle : emptyTitle
                            Component {
                                id: dockTitle
                                MediaLink {
                                    id: link
                                    text: titleLoader.title
                                    label: T.named(n.now)
                                    font.pixelSize: T.mediaTitle
                                    font.weight: Font.DemiBold
                                    contentItem: TitleText {
                                        entry: n.now
                                        text: link.text
                                        font: link.font
                                        color: link.hovered || link.activeFocus ? T.accent : T.text
                                    }
                                    ToolTip.visible: hovered && contentItem.cut()
                                    onClicked: n.showTrack(dock.details)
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
                            fontSize: T.body
                            showAlbum: width >= 200
                        }
                    }
                    ActionButton {
                        objectName: "dockFavorite"
                        implicitWidth: dock.button
                        readonly property var preference: n.preference(n.now, false)
                        readonly property bool liked: preference === true
                        visible: meta.width >= 220 && n.hasFavorites && preference !== undefined
                        enabled: n.canSetPreference(n.now, false)
                        glyph: liked ? "heart-filled" : "heart"
                        tint: liked ? T.mark : T.text
                        hint: liked ? qsTr("Remove from favorites") : qsTr("Add to favorites")
                        onClicked: n.setPreference(n.now, false, !liked)
                    }
                    ActionButton {
                        implicitWidth: dock.button
                        id: overflow
                        objectName: "mediaOverflow"
                        visible: mediaMenu.available(n.now)
                        glyph: "ellipsis"
                        hint: qsTr("Media actions")
                        onClicked: mediaMenu.showFor(n.now, overflow)
                    }
                }
            }
            Item {
                Layout.fillWidth: true
            }
            VolumeControl {
                id: volume
                sliderWidth: dock.volumeWidth
                Layout.rightMargin: T.gap
            }
            ActionButton {
                id: speaker
                objectName: "dockOutputs"
                implicitWidth: dock.button
                visible: n.canOutput
                glyph: player.state.local ? "monitor" : "speaker"
                active: player.state.local || outputsMenu.visible && outputsMenu.button === speaker
                hint: player.state.device || "Lecteurs"
                onClicked: outputsMenu.openFor(speaker, dock)
                Connections {
                    target: n
                    enabled: speaker.visible
                    function onOutputWanted() {
                        outputsMenu.openFor(speaker, dock);
                    }
                }
            }
            GlassButton {
                fill: "transparent"
                implicitWidth: dock.button
                objectName: "enterImmersive"
                glyph: "expand"
                hint: qsTr("Fullscreen player (F11)")
                onClicked: win.enterImmersive()
            }
        }
    }
}
