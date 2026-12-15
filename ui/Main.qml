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
        objectName: "sidebar"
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
                objectName: "searchField"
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
                onTextEdited: n.editSearch(text, false)
                onAccepted: n.editSearch(text, true)
                Keys.onDownPressed: if (n.page === "search")
                    content.item.focusSearchResults()
                Connections {
                    target: n
                    function onNavigated() {
                        if (n.page !== "search" || search.text.trim() !== n.query)
                            search.text = n.query;
                    }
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
                visible: sidebarPlaylists.count > 0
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
                model: sidebarPlaylists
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
        objectName: "stage"
        x: side.width
        y: T.gap
        width: parent.width - x - T.gap - panel.reservedWidth
        height: parent.height - y * 2
        radius: T.radius * 1.6
        color: T.bg
        clip: true
        property var feature: n.page === "settings" ? ({
                art: "qrc:/assets/art/0.jpg"
            }) : n.page === "detail" ? n.detail : catalog.first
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
                objectName: "toggleSidebar"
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
            anchors.rightMargin: T.pad + panel.width - panel.reservedWidth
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
                objectName: "toggleOutputs"
                pill: true
                visible: n.canOutput
                glyph: "monitor"
                hint: "Lecteurs"
                active: n.panel && n.outputs
                onClicked: n.showPanel(true)
            }
            ActionButton {
                objectName: "toggleQueue"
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
    Item {
        id: panel
        objectName: "rightPanel"
        readonly property real fullWidth: Math.min(win.width * 0.31, 310)
        property real reveal: n.panel ? 1 : 0
        property real docked: win.width > 1120 ? 1 : 0
        // Clear the dock vertically before the panel starts to overlay it.
        readonly property real reservedWidth: Math.round(width * Math.min(1, docked * 2))
        anchors.right: parent.right
        height: parent.height - Math.round(Math.min(1, (1 - docked) * 2) * (T.dock + T.pad + 2 * T.gap))
        width: Math.round(fullWidth * reveal)
        visible: width > 0
        clip: true
        Behavior on reveal {
            enabled: T.slow > 0
            NumberAnimation {
                duration: T.slow
                easing.type: T.curve
            }
        }
        Behavior on docked {
            enabled: T.slow > 0
            NumberAnimation {
                duration: T.slow
                easing.type: T.curve
            }
        }
        Rectangle {
            width: Math.round(panel.fullWidth)
            height: parent.height
            color: T.rail
            MouseArea {
                // Consume input over the overlay's empty areas, too.
                anchors.fill: parent
                acceptedButtons: Qt.AllButtons
                onWheel: wheel => wheel.accepted = true
            }
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: T.pad
                enabled: n.panel
                spacing: T.gap
                RowLayout {
                    LabelText {
                        Layout.fillWidth: true
                        text: n.outputs ? "Lecteurs" : "File d’attente"
                        font.pixelSize: T.heading
                        font.bold: true
                    }
                    ActionButton {
                        objectName: "closeRightPanel"
                        glyph: "x"
                        hint: "Fermer le panneau"
                        onClicked: n.panel = false
                    }
                }
                StackLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    currentIndex: n.outputs ? 1 : 0
                    ColumnLayout {
                        spacing: T.gap
                        LabelText {
                            text: "En écoute"
                            font.bold: true
                            Layout.topMargin: T.pad
                        }
                        Track {
                            visible: !!n.now.title
                            Layout.fillWidth: true
                            Layout.preferredHeight: T.track
                            entry: n.now
                            compact: true
                            current: true
                            onClicked: n.cmd(Source.Toggle)
                        }
                        LabelText {
                            text: "À suivre"
                            font.bold: true
                            Layout.topMargin: T.pad
                        }
                        ListView {
                            objectName: "queueList"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            model: n.next
                            delegate: Track {
                                required property var modelData
                                width: ListView.view.width
                                entry: modelData
                                compact: true
                                onClicked: if (n.demo)
                                    n.play(entry)
                                else
                                    n.cmd(Source.Jump, entry.index)
                            }
                            LabelText {
                                visible: parent.count === 0
                                width: parent.width
                                text: "Aucun morceau à suivre"
                                color: T.dim
                            }
                        }
                    }
                    ColumnLayout {
                        spacing: T.gap
                        ActionButton {
                            visible: n.canLocal && !n.demo
                            enabled: sourceSession.connected && !sourceSession.local
                            Layout.fillWidth: true
                            alignLeft: true
                            glyph: "monitor"
                            text: player.state.waiting ? "Connexion à ce PC…" : player.state.local ? "Ce PC · connecté" : sourceSession.local ? "Ce PC · indisponible" : "Écouter sur ce PC"
                            active: player.state.local
                            opacity: 1
                            onClicked: player.useLocal()
                        }
                        ListView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            model: player.devices
                            delegate: ActionButton {
                                required property var modelData
                                width: ListView.view.width
                                alignLeft: true
                                glyph: "speaker"
                                active: player.state.id === modelData.id
                                text: modelData.name || ""
                                onClicked: player.choose(modelData.id)
                            }
                            LabelText {
                                visible: parent.count === 0 && !sourceSession.local
                                width: parent.width
                                text: "Aucun lecteur disponible"
                                color: T.dim
                            }
                        }
                        ActionButton {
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
                n.open(catalog.first);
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
