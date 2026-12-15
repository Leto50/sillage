import Sillage 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: win
    Loader {
        id: sourcePrompt
        source: systemApp.promptPage
        readonly property bool blocking: !!item && item.visible
    }
    onVisibilityChanged: player.setVisible(win.visible && win.visibility !== Window.Minimized)
    MediaMenu {
        id: mediaMenu
    }
    visible: true
    width: 1320
    height: 820
    minimumWidth: 900
    minimumHeight: 580
    color: T.rail
    title: n.demo ? "Sillage · Démonstration" : "Sillage"
    Navigation {
        id: n
        onAlert: msg => {
            notice.text = msg;
            hide.restart();
        }
    }
    Shortcut {
        sequence: "Ctrl+K"
        enabled: n.canSearch && !sourcePrompt.blocking
        onActivated: {
            T.prefs.showSidebar = true;
            search.forceActiveFocus();
            search.selectAll();
        }
    }
    Shortcut {
        sequence: "Ctrl+,"
        enabled: !sourcePrompt.blocking
        onActivated: n.visit("settings")
    }
    Shortcut {
        sequence: "Alt+Left"
        enabled: !sourcePrompt.blocking
        onActivated: n.back(false)
    }
    Shortcut {
        sequence: "Space"
        enabled: !sourcePrompt.blocking && n.canPlay && !search.activeFocus && n.page !== "settings"
        onActivated: n.cmd(Source.Toggle)
    }
    Shortcut {
        sequence: "Escape"
        enabled: !sourcePrompt.blocking
        onActivated: {
            n.panel = false;
            stage.forceActiveFocus();
        }
    }
    Item {
        id: side
        width: T.prefs.showSidebar ? T.railWidth : 0
        height: parent.height
        clip: true
        Behavior on width {
            NumberAnimation {
                duration: T.slow
                easing.type: T.curve
            }
        }
        ColumnLayout {
            width: T.railWidth - 2 * T.gap
            x: T.gap
            y: T.pad
            height: parent.height - 2 * y
            spacing: T.gap
            Field {
                id: search
                visible: n.canSearch
                Layout.fillWidth: true
                placeholderText: "Rechercher"
                leftPadding: T.row
                ActionButton {
                    glyph: "search"
                    size: T.icon - 2
                    tint: T.dim
                    onClicked: search.forceActiveFocus()
                }
                onAccepted: if (text.trim()) {
                    n.visit("search", {}, text.trim());
                    stage.forceActiveFocus();
                }
            }
            Repeater {
                model: [["home", "house"], ["albums", "disc-3"], ["artists", "users-round"], ["tracks", "music-2"], ["playlists", "list-music"]]
                ColumnLayout {
                    required property var modelData
                    visible: n.canBrowse
                    Layout.fillWidth: true
                    spacing: T.gap
                    LabelText {
                        visible: modelData[0] === "albums"
                        text: "Bibliothèque"
                        font.pixelSize: T.small
                        font.bold: true
                        color: T.dim
                        Layout.leftMargin: T.gap
                        Layout.topMargin: T.gap
                    }
                    ActionButton {
                        alignLeft: true
                        Layout.fillWidth: true
                        text: n.labels[modelData[0]]
                        glyph: modelData[1]
                        active: n.page === modelData[0]
                        onClicked: n.visit(modelData[0])
                    }
                }
            }
            LabelText {
                visible: n.playlists.length > 0
                text: "Mes playlists"
                font.pixelSize: T.small
                font.bold: true
                color: T.dim
                Layout.leftMargin: T.gap
                Layout.topMargin: T.gap
            }
            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: n.playlists
                delegate: ItemDelegate {
                    required property var modelData
                    width: ListView.view.width
                    height: T.row
                    background: Rectangle {
                        color: parent.hovered ? T.hover : "transparent"
                        radius: T.radius
                    }
                    contentItem: RowLayout {
                        spacing: T.gap
                        Cover {
                            width: T.row - T.gap
                            art: modelData.art
                        }
                        LabelText {
                            Layout.fillWidth: true
                            text: modelData.title
                            font.pixelSize: T.body - 1
                        }
                    }
                    onClicked: n.open(modelData)
                }
            }
            ActionButton {
                Layout.fillWidth: true
                alignLeft: true
                glyph: "settings-2"
                text: "Réglages"
                active: n.page === "settings"
                onClicked: n.visit("settings")
            }
            RowLayout {
                Layout.leftMargin: T.gap
                spacing: T.gap
                Image {
                    source: "../assets/icon.svg"
                    sourceSize.width: T.row - T.gap
                    sourceSize.height: T.row - T.gap
                }
                ColumnLayout {
                    spacing: 0
                    LabelText {
                        text: "Sillage"
                        font.bold: true
                    }
                    LabelText {
                        Layout.maximumWidth: T.railWidth - T.row - T.margin
                        text: n.demo ? "Démonstration" : sourceSession.status
                        color: T.dim
                        font.pixelSize: T.small
                    }
                }
            }
        }
    }
    Rectangle {
        id: stage
        x: side.width
        y: T.gap
        width: parent.width - x - T.gap - (win.width > 1120 ? panel.width : 0)
        height: parent.height - y * 2
        radius: T.radius * 1.6
        color: T.bg
        clip: true
        property var feature: n.page === "settings" ? ({
                art: "qrc:/assets/art/0.jpg"
            }) : n.page === "detail" ? n.detail : n.rows.length ? n.rows[0] : ({})
        Image {
            anchors.fill: parent
            source: stage.feature.art || ""
            sourceSize: Qt.size(12, 12)
            asynchronous: true
            smooth: true
            opacity: T.artOpacity
            fillMode: Image.Stretch
        }
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop {
                    position: 0
                    color: T.artShade
                }
                GradientStop {
                    position: T.artFade
                    color: T.bg
                }
            }
        }
        Loader {
            id: content
            anchors.fill: parent
            sourceComponent: n.page === "settings" ? preferences : ["albums", "artists", "playlists"].includes(n.page) ? grid : tracks
            onLoaded: enter.restart()
            Connections {
                target: n
                function onPageChanged() {
                    enter.restart();
                }
            }
            ParallelAnimation {
                id: enter
                NumberAnimation {
                    target: content
                    property: "opacity"
                    from: 0
                    to: 1
                    duration: T.slow
                }
                NumberAnimation {
                    target: content
                    property: "anchors.topMargin"
                    from: T.pad
                    to: 0
                    duration: T.slow
                    easing.type: T.curve
                }
            }
        }
        Rectangle {
            width: parent.width
            height: T.track + T.pad
            gradient: Gradient {
                GradientStop {
                    position: 0
                    color: T.topShade
                }
                GradientStop {
                    position: 1
                    color: "transparent"
                }
            }
        }
        Row {
            x: T.pad
            y: T.gap
            spacing: T.gap
            ActionButton {
                pill: true
                glyph: "panel-left"
                hint: "Barre latérale"
                onClicked: T.prefs.showSidebar = !T.prefs.showSidebar
            }
            ActionButton {
                pill: true
                glyph: "chevron-left"
                enabled: n.history.length > 0
                hint: "Précédent"
                onClicked: n.back(false)
            }
            ActionButton {
                pill: true
                glyph: "chevron-right"
                enabled: n.future.length > 0
                hint: "Suivant"
                onClicked: n.back(true)
            }
        }
        Row {
            anchors.right: parent.right
            anchors.rightMargin: T.pad
            y: T.gap
            spacing: T.gap
            ActionButton {
                pill: true
                glyph: "refresh-cw"
                hint: "Actualiser"
                visible: n.page !== "settings"
                onClicked: n.refresh()
            }
            ActionButton {
                pill: true
                visible: n.canOutput
                glyph: "monitor"
                hint: "Lecteurs"
                active: n.panel && n.outputs
                onClicked: n.showPanel(true)
            }
            ActionButton {
                pill: true
                visible: n.canQueue
                glyph: "list-end"
                hint: "File d’attente"
                active: n.panel && !n.outputs
                onClicked: n.showPanel(false)
            }
        }
        Dock {
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.bottomMargin: T.pad
            width: parent.width - T.margin * 2
        }
        Rectangle {
            anchors.fill: parent
            color: "transparent"
            radius: parent.radius
            border.color: T.line
        }
    }
    Rectangle {
        id: panel
        anchors.right: parent.right
        height: parent.height
        width: n.panel ? Math.min(win.width * 0.31, 310) : 0
        color: T.rail
        clip: true
        Behavior on width {
            NumberAnimation {
                duration: T.slow
                easing.type: T.curve
            }
        }
        ColumnLayout {
            x: T.pad
            y: T.pad
            width: Math.min(win.width * 0.31, 310) - x * 2
            height: parent.height - y * 2
            spacing: T.gap
            RowLayout {
                LabelText {
                    Layout.fillWidth: true
                    text: n.outputs ? "Lecteurs" : "File d’attente"
                    font.pixelSize: T.heading
                    font.bold: true
                }
                ActionButton {
                    glyph: "x"
                    onClicked: n.panel = false
                }
            }
            ActionButton {
                visible: n.outputs && n.canLocal && !n.demo
                enabled: sourceSession.connected && !sourceSession.local
                Layout.fillWidth: true
                alignLeft: true
                glyph: "monitor"
                text: player.state.waiting ? "Connexion à ce PC…" : player.state.local ? "Ce PC · connecté" : sourceSession.local ? "Ce PC · indisponible" : "Écouter sur ce PC"
                active: player.state.local
                opacity: 1
                onClicked: player.useLocal()
            }
            LabelText {
                visible: !n.outputs
                text: "En écoute"
                font.bold: true
                Layout.topMargin: T.pad
            }
            Track {
                visible: !n.outputs && !!n.now.title
                Layout.fillWidth: true
                entry: n.now
                compact: true
                current: true
                onClicked: n.cmd(Source.Toggle)
            }
            LabelText {
                visible: !n.outputs
                text: "À suivre"
                font.bold: true
                Layout.topMargin: T.pad
            }
            ListView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: n.outputs ? Array.from(player.devices).filter(d => !player.state.local || d.id !== player.state.id) : n.next
                delegate: Loader {
                    required property var modelData
                    width: ListView.view.width
                    sourceComponent: n.outputs ? outputRow : queueRow
                    Component {
                        id: outputRow
                        ActionButton {
                            alignLeft: true
                            glyph: "speaker"
                            active: player.state.id === modelData.id
                            text: modelData.name || ""
                            onClicked: player.choose(modelData.id)
                        }
                    }
                    Component {
                        id: queueRow
                        Track {
                            entry: modelData
                            compact: true
                            onClicked: if (n.demo)
                                n.play(entry)
                            else
                                n.cmd(Source.Jump, entry.index)
                        }
                    }
                }
                LabelText {
                    visible: parent.count === 0 && !(n.outputs && sourceSession.local)
                    width: parent.width
                    text: n.outputs ? "Aucun lecteur disponible" : "Aucun morceau à suivre"
                    color: T.dim
                }
            }
            ActionButton {
                visible: n.outputs
                Layout.fillWidth: true
                primary: true
                pill: true
                text: "Réglages audio"
                onClicked: {
                    n.panel = false;
                    n.visit("settings");
                }
            }
        }
    }
    Component {
        id: preferences
        Preferences {}
    }
    Component {
        id: grid
        LibraryGrid {}
    }
    Component {
        id: tracks
        TrackPage {}
    }
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        y: T.pad
        color: T.surface
        radius: T.radius
        border.color: T.line
        width: Math.min(win.width - T.margin, notice.implicitWidth + T.margin)
        height: notice.height + T.pad
        visible: hide.running
        LabelText {
            id: notice
            anchors.centerIn: parent
            width: parent.width - T.margin
            wrapMode: Text.Wrap
        }
        Timer {
            id: hide
            interval: 4600
        }
    }
    property int step: 0
    function exercise() {
        cycle.start();
    }
    Timer {
        id: cycle
        interval: 360
        repeat: true
        onTriggered: {
            switch (win.step++) {
            case 0:
                n.open(n.rows[0]);
                break;
            case 1:
                n.showPanel(false);
                break;
            case 2:
                n.visit("albums");
                break;
            case 3:
                n.visit("artists");
                break;
            case 4:
                n.visit("playlists");
                break;
            case 9:
                n.visit("tracks");
                break;
            case 5:
                n.visit("search", {}, "a");
                break;
            case 6:
                n.visit("settings");
                break;
            case 7:
                n.showPanel(true);
                break;
            case 8:
                n.panel = false;
                n.visit("home");
                break;
            default:
                Qt.quit();
            }
        }
    }
}
