import Sillage 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: win
    readonly property int shellTop: T.fixed && T.playerTop ? T.dock : 0
    readonly property int shellHeight: height - (T.fixed ? T.dock : 0)
    readonly property bool windowShortcutsEnabled: !sourcePrompt.blocking
    // Supplied by trusted application code.
    property Component playbackControls: defaultPlaybackControls
    Loader {
        id: sourcePrompt
        source: systemApp.promptPage
        readonly property bool blocking: !!item && item.visible
    }
    onVisibilityChanged: player.setVisible(win.visible && win.visibility !== Window.Minimized)
    // Lyrics load and follow playback only while a view shows them.
    Binding {
        target: lyrics
        property: "enabled"
        value: n.panel && n.lyricsPanel && win.visible && win.visibility !== Window.Minimized
    }
    // Analysis is requested only for what a view shows: tempo and key in the queue panel, the
    // envelope when the waveform progress bar is selected.
    Binding {
        target: analysis
        property: "detailsEnabled"
        value: n.panel && !n.outputs && !n.lyricsPanel && win.visible
               && win.visibility !== Window.Minimized
    }
    Binding {
        target: analysis
        property: "waveformEnabled"
        value: T.theme.progressStyle === "waveform" && win.visible
               && win.visibility !== Window.Minimized
    }
    MediaMenu {
        id: mediaMenu
        windowContent: win.contentItem
    }
    onActiveChanged: if (!active && mediaMenu.visible)
        mediaMenu.close()
    visible: true
    width: 1320
    height: 820
    minimumWidth: 900
    minimumHeight: 580
    color: T.rail
    font.family: T.family
    font.pixelSize: T.body
    palette.toolTipBase: T.surface
    palette.toolTipText: T.text
    palette.dark: T.line
    title: n.demo ? "Sillage · Démonstration" : "Sillage"
    Navigation {
        id: n
        onNavigated: mediaMenu.close()
        captureView: () => content.item?.capturePosition?.() ?? null
        onRestoreView: position => content.item?.restorePosition?.(position)
        onAlert: msg => {
            notice.text = msg;
            hide.restart();
        }
    }
    Shortcut {
        sequence: "Ctrl+K"
        enabled: n.canSearch && win.windowShortcutsEnabled
        onActivated: {
            T.showSidebar = true;
            search.forceActiveFocus();
            search.selectAll();
            search.suggest();
        }
    }
    Shortcut {
        sequence: "Ctrl+L"
        enabled: n.canLyrics && win.windowShortcutsEnabled
        onActivated: n.showLyrics()
    }
    Shortcut {
        sequence: "Ctrl+I"
        enabled: n.canShowTrack && !!n.now.key && n.now.kind === "track" && win.windowShortcutsEnabled
        onActivated: n.showTrack(n.withMediaDetails(n.now))
    }
    Shortcut {
        sequence: "Ctrl+,"
        enabled: win.windowShortcutsEnabled
        onActivated: n.visit("settings")
    }
    Shortcut {
        sequence: "Ctrl+Shift+R"
        enabled: win.windowShortcutsEnabled
        onActivated: systemApp.reload()
    }
    Shortcut {
        sequence: "Alt+Left"
        enabled: win.windowShortcutsEnabled
        onActivated: n.back(false)
    }
    Shortcut {
        sequence: "Alt+Right"
        enabled: win.windowShortcutsEnabled && n.future.length > 0
        onActivated: n.back(true)
    }
    Shortcut {
        sequence: "Space"
        enabled: win.windowShortcutsEnabled && !mediaMenu.visible && n.canPlay && !search.activeFocus && !win.activeFocusItem?.mediaTarget && n.page !== "settings"
        onActivated: n.cmd(Source.Toggle)
    }
    Shortcut {
        sequence: "Escape"
        enabled: win.windowShortcutsEnabled && !mediaMenu.visible
        onActivated: {
            if (search.suggesting) {
                search.dismiss();
                return;
            }
            n.panel = false;
            stage.forceActiveFocus();
        }
    }
    Item {
        id: side
        objectName: "sidebar"
        // The user can widen navigation from its default up to the width of the right panel.
        readonly property int minimumWidth: T.railWidth
        readonly property int maximumWidth: Math.max(minimumWidth, Math.round(panel.fullWidth))
        property real dragWidth: -1
        readonly property int railWidth: Math.round(Math.max(minimumWidth, Math.min(maximumWidth,
            dragWidth >= 0 ? dragWidth : systemApp.sidebarWidth)))
        property real reveal: T.showSidebar ? 1 : 0
        x: T.sidebarRight ? win.width - width : 0
        width: Math.round(railWidth * reveal)
        y: win.shellTop
        height: win.shellHeight
        enabled: T.showSidebar
        clip: true
        Behavior on reveal {
            enabled: T.slow > 0 && !systemApp.updatingTheme
            NumberAnimation {
                duration: T.slow
                easing.type: T.curve
            }
        }
        MouseArea {
            id: sideResizer
            objectName: "sidebarResizer"
            property real pressX
            property real pressWidth
            x: T.sidebarRight ? 0 : side.width - width
            width: T.gap
            height: parent.height
            z: 1
            enabled: side.maximumWidth > side.minimumWidth
            hoverEnabled: true
            preventStealing: true
            cursorShape: Qt.SizeHorCursor
            Accessible.role: Accessible.Separator
            Accessible.name: qsTr("Resize navigation")
            onPressed: mouse => {
                pressX = mapToItem(null, mouse.x, 0).x;
                pressWidth = side.railWidth;
                side.dragWidth = pressWidth;
            }
            onPositionChanged: mouse => {
                if (!pressed)
                    return;
                const delta = mapToItem(null, mouse.x, 0).x - pressX;
                side.dragWidth = pressWidth + (T.sidebarRight ? -delta : delta);
            }
            onReleased: {
                systemApp.sidebarWidth = side.railWidth > side.minimumWidth ? side.railWidth : 0;
                side.dragWidth = -1;
            }
            onCanceled: side.dragWidth = -1
            // The release that follows commits the default width.
            onDoubleClicked: side.dragWidth = side.minimumWidth
            Rectangle {
                x: Math.round((parent.width - width) / 2)
                width: 2
                height: parent.height
                radius: 1
                color: sideResizer.pressed ? T.accent : T.line
                opacity: sideResizer.pressed || sideResizer.containsMouse ? 1 : 0
                Behavior on opacity {
                    enabled: T.fast > 0
                    NumberAnimation {
                        duration: T.fast
                    }
                }
            }
        }
        ColumnLayout {
            width: side.railWidth - 2 * T.gap
            x: T.gap
            y: T.pad
            height: parent.height - 2 * y
            spacing: T.gap
            SearchBox {
                id: search
                objectName: "searchField"
                visible: n.canSearch
                enabled: n.canSearch && T.showSidebar
                Layout.fillWidth: true
                // Stop above the player when it sits at the bottom.
                selectorHeight: win.shellHeight - T.pad - height - 2 * T.gap
                    - (!T.fixed && !T.playerTop ? T.dock + T.pad : 0)
                onResultsRequested: content.item?.focusSearchResults?.()
                onEntityOpened: stage.forceActiveFocus()
            }
            Repeater {
                model: [["home", "house"], ["albums", "disc-3"], ["artists", "users-round"], ["tracks", "music-2"], ["playlists", "list-music"]]
                ColumnLayout {
                    required property var modelData
                    visible: modelData[0] === "home" ? n.canHome : n.canBrowse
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
                id: playlistList
                objectName: "sidebarPlaylistList"
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: sidebarPlaylists
                ThemeScrollAnchor {
                    view: playlistList
                    cellHeight: T.row
                }
                delegate: ItemDelegate {
                    id: playlist
                    required property var modelData
                    readonly property int coverSize: T.row - T.gap
                    readonly property bool mediaTarget: true
                    readonly property bool selected: n.page === "detail" && n.detail.key === modelData.key
                    Accessible.name: modelData.title
                    ToolTip.visible: hovered && playlistTitle.truncated
                    ToolTip.text: modelData.title
                    ToolTip.delay: T.tooltipDelay
                    Keys.forwardTo: [playlistContext]
                    MediaContext {
                        id: playlistContext
                        entry: playlist.modelData
                    }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    width: ListView.view.width
                    height: T.row
                    verticalPadding: (height - coverSize) / 2
                    background: Rectangle {
                        color: playlist.selected ? Qt.alpha(T.accent, 0.16) : playlist.hovered ? T.hover : "transparent"
                        radius: T.radius
                        border.width: playlist.visualFocus ? T.border : 0
                        border.color: T.focusRing
                    }
                    contentItem: RowLayout {
                        spacing: T.gap
                        Cover {
                            objectName: "sidebarPlaylistCover"
                            Layout.preferredWidth: playlist.coverSize
                            Layout.preferredHeight: playlist.coverSize
                            art: modelData.art
                        }
                        LabelText {
                            id: playlistTitle
                            objectName: "sidebarPlaylistTitle"
                            Layout.fillWidth: true
                            text: modelData.title
                            color: playlist.selected ? T.accent : T.text
                            textFormat: Text.PlainText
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
                visible: side.height >= 540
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
                        Layout.maximumWidth: Math.max(0, side.railWidth - T.row - T.margin)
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
        x: T.sidebarRight ? 0 : side.width
        y: win.shellTop + T.gap
        width: parent.width - side.width - T.gap - panel.reservedWidth
        height: win.shellHeight - T.pad
        radius: T.radius * 1.6
        color: T.bg
        clip: true
        readonly property bool playlistBackdrop: n.page === "detail" && n.detail.kind === "playlist"
            && T.theme.blur && !!feature.art
        property var feature: n.page === "settings" ? ({
                art: "qrc:/assets/art/0.jpg"
            }) : n.page === "detail" ? n.detailHeader() : n.page === "track" ? n.detail
                : n.page === "home" ? home.backdrop : catalog.first
        Image {
            id: artwork
            objectName: "backdrop"
            anchors.fill: parent
            visible: !effect.item
            source: T.artOpacity > 0 ? stage.feature.art || "" : ""
            sourceSize: T.theme.blur ? Qt.size(128, 128) : Qt.size(768, 768)
            asynchronous: true
            smooth: true
            opacity: T.artOpacity * (stage.playlistBackdrop ? 0.50 : 1)
            fillMode: Image.PreserveAspectCrop
        }
        Loader {
            id: effect
            objectName: "backdropEffect"
            anchors.fill: parent
            active: T.theme.blur && artwork.status === Image.Ready && GraphicsInfo.api !== GraphicsInfo.Software
            source: "BackdropBlur.qml"
            opacity: T.artOpacity * (stage.playlistBackdrop ? 0.50 : 1)
        }
        Rectangle {
            anchors.fill: parent
            visible: T.artOpacity > 0
            gradient: Gradient {
                GradientStop {
                    position: 0
                    color: stage.playlistBackdrop ? Qt.alpha(T.accent, 0.20) : T.artShade
                }
                GradientStop {
                    position: T.artFade
                    color: T.bg
                }
            }
        }
        Loader {
            id: content
            objectName: "pageContent"
            anchors.fill: parent
            anchors.topMargin: n.page === "settings" ? 0 : T.pageTop
            sourceComponent: n.page === "settings" ? preferences
                : n.page === "home" ? homePage
                : n.page === "track" ? trackDetail
                : n.page === "search" && n.category === "all" ? overview
                : ["albums", "artists", "playlists"].includes(n.page)
                    || n.page === "search" && n.category !== "track" ? grid : tracks
            onLoaded: animateEntry()
            function animateEntry() {
                if (T.slow > 0)
                    enter.restart();
            }
            Connections {
                target: n
                function onPageChanged() {
                    content.animateEntry();
                }
            }
            Connections {
                target: T
                function onSlowChanged() {
                    if (T.slow === 0 && enter.running)
                        enter.complete();
                }
            }
            transform: Translate { id: pageOffset }
            ParallelAnimation {
                id: enter
                NumberAnimation {
                    target: content
                    property: "opacity"
                    from: 0
                    to: 1
                    duration: T.slow
                    easing.type: T.curve
                }
                NumberAnimation {
                    target: pageOffset
                    property: "y"
                    from: T.fullMotion ? T.pad : 0
                    to: 0
                    duration: T.slow
                    easing.type: T.curve
                }
            }
        }
        Rectangle {
            width: parent.width
            height: T.header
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
                onClicked: T.showSidebar = !T.showSidebar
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
                active: n.panel && n.outputs && !n.lyricsPanel
                onClicked: n.showPanel(true)
            }
            ActionButton {
                objectName: "toggleQueue"
                pill: true
                visible: n.canQueue
                glyph: "list-end"
                hint: "File d’attente"
                active: n.panel && !n.outputs && !n.lyricsPanel
                onClicked: n.showPanel(false)
            }
            ActionButton {
                objectName: "toggleLyrics"
                pill: true
                visible: n.canLyrics
                glyph: "mic-vocal"
                hint: qsTr("Lyrics")
                active: n.panel && n.lyricsPanel
                onClicked: n.showLyrics()
            }
        }
        // Qt Quick clips children to a rectangle. Cover only the four corners
        // so scrolling doesn't require a texture the size of the whole page.
        Repeater {
            model: stage.radius > 0 ? 4 : 0
            delegate: Canvas {
                required property int index
                readonly property color outside: win.color
                readonly property real curve: stage.radius
                width: Math.ceil(curve)
                height: width
                x: index === 1 || index === 2 ? stage.width - width : 0
                y: index >= 2 ? stage.height - height : 0
                rotation: index * 90
                antialiasing: true
                onOutsideChanged: requestPaint()
                onCurveChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d");
                    ctx.clearRect(0, 0, width, height);
                    ctx.beginPath();
                    ctx.moveTo(0, 0);
                    ctx.lineTo(curve, 0);
                    ctx.arc(curve, curve, curve, -Math.PI / 2, -Math.PI, true);
                    ctx.closePath();
                    ctx.fillStyle = outside;
                    ctx.fill();
                }
            }
        }
        Rectangle {
            anchors.fill: parent
            color: "transparent"
            radius: parent.radius
            border.width: T.border
            border.color: T.line
        }
    }
    Loader {
        objectName: "playerDock"
        x: T.fixed ? 0 : stage.x + T.margin
        y: T.fixed ? (T.playerTop ? 0 : win.height - height)
                   : stage.y + (T.playerTop ? T.header : stage.height - height - T.pad)
        width: T.fixed ? win.width : stage.width - T.margin * 2
        height: T.dock
        sourceComponent: win.playbackControls
    }
    Item {
        id: panel
        objectName: "rightPanel"
        readonly property real fullWidth: Math.min(win.width * 0.31, 310)
        property real reveal: n.panel ? 1 : 0
        property real docked: win.width > 1120 ? 1 : 0
        readonly property real reservedWidth: Math.round(width * Math.min(1, docked * 2))
        readonly property int playerClearance: T.playerSpace ? T.playerSpace + T.pad + 2 * T.gap : 0
        readonly property real overlayClearance: Math.min(1, (1 - docked) * 2)
        anchors.right: parent.right
        anchors.rightMargin: T.sidebarRight ? side.width : 0
        y: win.shellTop + (T.playerTop && T.playerSpace ? Math.round((T.header + T.playerSpace + T.pad) * overlayClearance) : 0)
        height: win.shellHeight - (y - win.shellTop) - (T.playerTop || T.fixed ? 0 : Math.round(playerClearance * overlayClearance))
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
            enabled: T.slow > 0 && !systemApp.updatingTheme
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
                        text: n.lyricsPanel ? qsTr("Lyrics") : n.outputs ? "Lecteurs" : "File d’attente"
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
                    currentIndex: n.lyricsPanel ? 2 : n.outputs ? 1 : 0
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
                        MusicalFacts {
                            visible: !!n.now.title && (!!summary || !!note)
                            Layout.fillWidth: true
                        }
                        LabelText {
                            text: "À suivre"
                            font.bold: true
                            Layout.topMargin: T.pad
                        }
                        ListView {
                            id: queueList
                            objectName: "queueList"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            clip: true
                            model: n.next
                            ThemeScrollAnchor {
                                view: queueList
                                cellHeight: T.track
                            }
                            delegate: Track {
                                required property var modelData
                                required property int index
                                width: ListView.view.width
                                entry: modelData
                                number: entry.index >= 0 ? entry.index + 1 : index + 1
                                compact: true
                                upcoming: true
                                onClicked: n.playUpcoming(entry)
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
                    LyricsPanel {}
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
        id: overview
        SearchOverview {}
    }
    Component {
        id: homePage
        HomePage {}
    }
    Component {
        id: tracks
        TrackPage {}
    }
    Component {
        id: trackDetail
        TrackDetail {}
    }
    Component {
        id: defaultPlaybackControls
        Dock {}
    }
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        y: win.shellTop + T.pad
        color: T.surface
        radius: T.radius
        border.color: T.line
        width: Math.min(win.width - T.margin, notice.implicitWidth + T.margin)
        height: notice.height + T.pad
        border.width: T.border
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
                n.open(home.first("album"));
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
            case 10:
                n.showLyrics();
                break;
            case 11:
                n.showPanel(false);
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
