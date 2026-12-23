import Sillage 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: win
    readonly property int shellTop: T.fixed && T.playerTop ? T.dock : 0
    readonly property int shellHeight: height - (T.fixed ? T.dock : 0)
    readonly property bool shown: visible && visibility !== Window.Minimized
    readonly property bool windowShortcutsEnabled: !sourcePrompt.blocking && !playlistDialogs.active && !immersive
    property bool immersive: false
    property int priorVisibility: Window.Windowed
    property Item priorFocus
    property bool showWords: true
    readonly property bool immersiveQueue: (immersiveLoader.item as ImmersivePlayer)?.queue ?? false
    readonly property SearchBox search: sideContent.search

    function enterImmersive() {
        if (immersive || sourcePrompt.blocking)
            return;
        search.dismiss();
        mediaMenu.close();
        priorFocus = activeFocusItem;
        priorVisibility = visibility;
        immersive = true;
        showFullScreen();
    }
    function exitImmersive() {
        if (!immersive)
            return;
        immersive = false;
        visibility = priorVisibility;
        (priorFocus?.visible && priorFocus.enabled ? priorFocus : stage).forceActiveFocus();
        priorFocus = null;
    }
    Shortcut {
        sequence: "F11"
        enabled: !sourcePrompt.blocking && !mediaMenu.visible && !playlistDialogs.active
        onActivated: win.immersive ? win.exitImmersive() : win.enterImmersive()
    }
    // Supplied by trusted application code.
    property Component playbackControls: defaultPlaybackControls
    Loader {
        id: sourcePrompt
        source: systemApp.promptPage
        readonly property bool blocking: !!item && item.visible
    }
    onShownChanged: player.setVisible(shown)
    Binding {
        target: T
        property: "immersive"
        value: win.immersive
    }
    Binding {
        target: T
        property: "shortWindow"
        value: win.height < 700
    }
    // Lyrics load and follow playback only while a view shows them.
    Binding {
        target: lyrics
        property: "enabled"
        value: win.shown && (win.immersive ? win.showWords && n.canLyrics && !win.immersiveQueue
                                           : n.panel && n.lyricsPanel)
    }
    // Analysis is requested only for what a view shows: tempo and key in the queue panel, the
    // envelope when the waveform progress bar is selected.
    Binding {
        target: analysis
        property: "detailsEnabled"
        value: win.shown && !win.immersive && n.panel && !n.outputs && !n.lyricsPanel
    }
    Binding {
        target: analysis
        property: "waveformEnabled"
        value: T.theme.progressStyle === "waveform" && win.shown
    }
    MediaMenu {
        id: mediaMenu
        windowContent: win.contentItem
    }
    PlaylistDialogs {
        id: playlistDialogs
        anchors.fill: parent
    }
    onActiveChanged: if (!active && mediaMenu.visible)
        mediaMenu.close()
    visible: true
    width: 1320
    height: 820
    minimumWidth: 900
    minimumHeight: 580
    // The columns fade into this colour around the page.
    color: columnArt.tones.window
    font.family: T.family
    font.pixelSize: T.body
    palette.toolTipBase: T.surface
    palette.toolTipText: T.text
    palette.dark: T.line
    title: n.demo ? "Sillage · Démonstration" : "Sillage"
    Navigation {
        id: n
        onNavigated: showPage()
        onStayed: showPage()
        function showPage() {
            mediaMenu.close();
            win.exitImmersive();
        }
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
        enabled: win.windowShortcutsEnabled && !mediaMenu.visible && !n.mover
        onActivated: {
            if (search.suggesting) {
                search.dismiss();
                return;
            }
            n.panel = false;
            stage.forceActiveFocus();
        }
    }
    // Both columns use a single tiny sample of the playing cover. A late
    // result must never tint a different track or the idle window.
    Image {
        id: columnArt
        objectName: "columnArtwork"
        visible: false
        width: 32
        height: width
        sourceSize: Qt.size(width, height)
        asynchronous: true
        source: !T.solidColumns && T.theme.columnTint === "playback"
            && T.theme.showBackdrop && n.playing && n.now.art
            ? player.artwork(n.now.art, width) : ""
        property var sample: null
        readonly property var tones: T.theme && systemApp.columnColors(sample)
        readonly property bool canSample: win.shown && !win.immersive && status === Image.Ready
            && (side.width > 0 || panel.visible) && !sample
        onSourceChanged: {
            sample = null;
            Qt.callLater(sampleCover);
        }
        onCanSampleChanged: if (canSample) Qt.callLater(sampleCover)
        function sampleCover() {
            if (!canSample)
                return;
            const url = source.toString();
            grabToImage(result => {
                if (canSample && source.toString() === url)
                    sample = result.image;
            }, sourceSize);
        }
    }
    Item {
        id: side
        objectName: "sidebar"
        visible: !win.immersive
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
        ColumnSurface {
            objectName: "navigationSurface"
            anchors.fill: parent
            tones: columnArt.tones.navigation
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
        SidebarContent {
            id: sideContent
            objectName: "sidebarContent"
            x: T.tight ? 11 : 12
            y: T.tight ? 10 : 17
            width: side.railWidth - 2 * x
            height: parent.height - y - (T.tight ? 12 : 16)
        }
    }
    ColumnEdge {
        id: sideEdge
        objectName: "navigationEdge"
        tones: columnArt.tones.navigation
        presence: side.reveal
        outside: win.color
        corner: stage.radius
        onRight: T.sidebarRight
        x: onRight ? side.x + overlap - width : side.width - overlap
        y: side.y
        height: side.height
    }
    ColumnEdge {
        id: panelEdge
        objectName: "panelEdge"
        tones: columnArt.tones.panel
        presence: panel.reveal * panel.docked
        outside: win.color
        corner: stage.radius
        onRight: true
        x: panel.x + overlap - width
        y: panel.y
        height: panel.height
    }
    Rectangle {
        id: stage
        objectName: "stage"
        visible: !win.immersive
        x: T.sidebarRight ? 0 : side.width
        y: win.shellTop + T.gap
        width: parent.width - side.width - T.gap - panel.reservedWidth
        height: win.shellHeight - T.pad
        radius: T.radius * 1.6
        color: T.bg
        clip: true
        // Pages fill the stage. They leave room for the toolbar and the player inside their
        // scrolling content, so that covers pass behind the glass instead of stopping at a line.
        Item {
            id: sheet
            anchors.fill: parent
            PageGlass {
                id: pane
                anchors.fill: parent
                radius: stage.radius
                // Only the subject of a detail page owns artwork. Lists have no cover.
                art: n.page === "detail" ? (content.item as ArtistPage)?.backdrop ?? n.backdrop
                    : n.page === "track" ? (content.item as TrackDetail)?.entry.art || "" : ""
            }
            Loader {
                id: content
                objectName: "pageContent"
                anchors.fill: parent
                anchors.bottomMargin: n.page === "settings" && !T.playerTop && !T.fixed ? T.dock + T.pad : 0
                // Keep shelf arrows and page actions accessible beside an overlay.
                anchors.rightMargin: n.page === "detail" || n.page === "settings" || n.page === "home"
                    ? panel.width - panel.reservedWidth : 0
                sourceComponent: ({
                        settings: preferences,
                        home: homePage,
                        track: trackDetail,
                        artist: artistPage,
                        overview,
                        grid
                    })[n.view] || tracks
                onLoaded: animateEntry()
                function animateEntry() {
                    // The page of an artist brings in its photo and its texts by itself.
                    if (T.slow > 0 && n.viewOfPage() !== "artist")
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
        }
        PageToolbar {
            width: parent.width
            page: sheet
            colors: pane.colors
            covered: panel.width - panel.reservedWidth
        }
        // Qt Quick clips children to a rectangle. Cover only the four corners
        // so scrolling doesn't require a texture the size of the whole page.
        Repeater {
            model: stage.radius > 0 ? 4 : 0
            delegate: Canvas {
                required property int index
                readonly property real curve: stage.radius
                readonly property bool atRight: index === 1 || index === 2
                readonly property bool atBottom: index >= 2
                // The visible part of a corner lies near its tip.
                readonly property real level: atBottom ? win.shellHeight - T.gap - curve * 0.2
                                                       : T.gap + curve * 0.2
                readonly property color outside: {
                    const behind = atRight === T.sidebarRight ? sideEdge.over(win.color, level) : win.color;
                    return atRight ? panelEdge.over(behind, level) : behind;
                }
                width: Math.ceil(curve)
                height: width
                x: atRight ? stage.width - width : 0
                y: atBottom ? stage.height - height : 0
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
            border.width: pane.accelerated ? 0 : T.border
            border.color: T.line
        }
    }
    Loader {
        objectName: "playerDock"
        visible: !win.immersive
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
        visible: width > 0 && !win.immersive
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
        ColumnSurface {
            width: Math.round(panel.fullWidth)
            height: parent.height
            objectName: "panelSurface"
            tones: columnArt.tones.panel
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
                    PanelButton {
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
                    QueuePanel {}
                    ColumnLayout {
                        spacing: T.gap
                        OutputList {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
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
        Preferences { glass: pane }
    }
    Component {
        id: grid
        LibraryGrid { colors: pane.colors }
    }
    Component {
        id: overview
        SearchOverview { colors: pane.colors }
    }
    Component {
        id: homePage
        HomePage {}
    }
    Component {
        id: tracks
        TrackPage { colors: pane.colors }
    }
    Component {
        id: artistPage
        ArtistPage { colors: pane.colors }
    }
    Component {
        id: trackDetail
        TrackDetail { colors: pane.colors }
    }
    Component {
        id: defaultPlaybackControls
        Dock {}
    }
    Loader {
        id: immersiveLoader
        anchors.fill: parent
        active: win.immersive && win.shown
        focus: active
        sourceComponent: Component {
            ImmersivePlayer {}
        }
        onLoaded: (item as Item).forceActiveFocus()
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
