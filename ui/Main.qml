import Sillage 1.0
import QtQuick
import QtQuick.Controls

ApplicationWindow {
    id: win
    // What a fixed player leaves of the window. The columns go on behind it, and the page ends there.
    readonly property int shellTop: T.fixed && T.playerTop ? T.dock : 0
    readonly property int shellHeight: height - (T.fixed ? T.dock : 0)
    // Between the page and the end of that room.
    readonly property int pageAbove: T.fixed && T.playerTop ? 0 : T.gap
    readonly property int pageBelow: T.fixed && !T.playerTop ? 0 : T.gap
    readonly property bool shown: visible && visibility !== Window.Minimized
    // The keys write in a text field, or press what Tab outlined. A slider only takes the arrows.
    readonly property bool keysTaken: activeFocusItem instanceof TextInput
        || !(activeFocusItem instanceof Scrub)
            && (activeFocusItem?.visualFocus ?? activeFocusItem?.mediaTarget ?? false)
    // Neither a question nor the large cover is in front.
    readonly property bool uncovered: !sourcePrompt.blocking && !playlistDialogs.active && !coverZoom.visible
    readonly property bool windowShortcutsEnabled: uncovered && !immersive
    property bool immersive: false
    property int priorVisibility: Window.Windowed
    property Item priorFocus
    // Tab had outlined it.
    property bool priorOutline: false
    property bool showWords: true
    readonly property bool immersiveQueue: (immersiveLoader.item as ImmersivePlayer)?.queue ?? false
    readonly property SearchBox search: sideContent.search

    function enterImmersive() {
        if (immersive || sourcePrompt.blocking)
            return;
        search.dismiss();
        closeMenus();
        // A text field does not get the keyboard back.
        priorFocus = activeFocusItem instanceof TextInput ? null : activeFocusItem;
        priorOutline = activeFocusItem?.visualFocus ?? false;
        priorVisibility = visibility;
        immersive = true;
        showFullScreen();
    }
    function exitImmersive() {
        if (!immersive)
            return;
        immersive = false;
        visibility = priorVisibility;
        const back = priorFocus?.visible && priorFocus.enabled ? priorFocus : stage;
        back.forceActiveFocus(priorOutline ? Qt.TabFocusReason : Qt.OtherFocusReason);
        priorFocus = null;
    }
    Shortcut {
        sequence: "F11"
        enabled: !sourcePrompt.blocking && !win.menuOpen && !playlistDialogs.active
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
    Binding {
        target: T
        property: "screenScale"
        value: Screen.devicePixelRatio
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
        value: win.shown && !win.immersive && n.panel && !n.lyricsPanel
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
    SelectionMenu {
        id: selectionMenu
        windowContent: win.contentItem
    }
    OutputsMenu {
        id: outputsMenu
        windowContent: win.contentItem
    }
    // The menu that is open, whichever page it belongs to. Each menu tells it.
    property GlassMenu openMenu: null
    readonly property bool menuOpen: !!openMenu
    function closeMenus() {
        openMenu?.close();
    }
    PlaylistDialogs {
        id: playlistDialogs
        anchors.fill: parent
    }
    CoverZoom { id: coverZoom }
    onActiveChanged: if (!active)
        closeMenus()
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
            win.closeMenus();
            coverZoom.close();
            win.exitImmersive();
        }
        captureView: () => content.item?.capturePosition?.() ?? null
        onRestoreView: position => content.item?.restorePosition?.(position)
        onAlert: msg => {
            notice.text = msg;
            hide.restart();
        }
    }
    SettingsState {
        id: setup
    }
    function openSearch() {
        T.showSidebar = true;
        search.forceActiveFocus();
        search.selectAll();
        search.suggest();
    }
    Shortcut {
        sequence: "Ctrl+K"
        enabled: n.canSearch && win.windowShortcutsEnabled
        onActivated: win.openSearch()
    }
    // Searches the open list. A page without one leads to the search of everything.
    Shortcut {
        sequence: "Ctrl+F"
        enabled: (n.list.searchable || n.canSearch) && win.windowShortcutsEnabled
        onActivated: n.list.searchable ? n.list.search() : win.openSearch()
    }
    // Picks every song of the open list.
    Shortcut {
        sequence: "Ctrl+A"
        enabled: n.picks.offered && win.windowShortcutsEnabled && !win.menuOpen
        onActivated: selection.all(n.more)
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
        autoRepeat: false
        enabled: win.windowShortcutsEnabled && !win.menuOpen && n.canPlay && !win.keysTaken
        onActivated: n.cmd(Source.Toggle)
    }
    Shortcut {
        sequence: "Escape"
        enabled: win.windowShortcutsEnabled && !win.menuOpen && !n.mover
        onActivated: {
            if (search.suggesting) {
                search.dismiss();
                return;
            }
            if (n.picks.any)
                n.picks.cancel();
            else if (n.list.searching)
                n.list.close();
            else
                n.panel = false;
            stage.forceActiveFocus();
        }
    }
    PlayerKeys {
        free: win.uncovered && !win.menuOpen
        typing: win.activeFocusItem instanceof TextInput
        onUsed: (immersiveLoader.item as ImmersivePlayer)?.wake()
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
            && (side.width > 0 || panel.visible || T.fixed) && !sample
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
    ColumnSurface {
        id: sideSurface
        objectName: "navigationSurface"
        visible: side.visible
        x: side.x
        width: side.width
        height: win.height
        tones: columnArt.tones.navigation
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
            x: T.railInset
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
        height: win.height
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
        // The frame of the window shows on both sides of the page, except beside navigation on the
        // left.
        readonly property int indent: Math.round(T.gap * (T.sidebarRight ? 1 : 1 - side.reveal))
        x: (T.sidebarRight ? 0 : side.width) + indent
        y: win.shellTop + win.pageAbove
        width: parent.width - side.width - indent - T.gap - panel.reservedWidth
        height: win.shellHeight - win.pageAbove - win.pageBelow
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
                // Only the subject of a detail page owns artwork. The others follow the music.
                art: n.page === "detail" ? (content.item as ArtistPage)?.backdrop ?? n.backdrop
                    : n.page === "track" ? (content.item as TrackDetail)?.entry.art || "" : ""
                awaiting: n.page === "detail" || n.page === "track"
                playing: n.now.art || ""
            }
            Loader {
                id: content
                objectName: "pageContent"
                anchors.fill: parent
                // Nothing of the page hides under a panel that lies over it.
                anchors.rightMargin: panel.covering
                sourceComponent: ({
                        settings: setup.welcome ? welcome : preferences,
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
            covered: panel.covering
            onResultsRequested: content.item?.focusSearchResults?.()
            onFinished: stage.forceActiveFocus()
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
                readonly property real level: stage.y + (atBottom ? stage.height - curve * 0.2 : curve * 0.2)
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
        // Nothing can play before there is a source. A fixed player keeps its place in the window.
        visible: !win.immersive && (!setup.welcome || T.fixed)
        // The column of the queue goes on behind a fixed player.
        z: T.fixed ? 1 : 0
        // A floating player keeps the width that both columns leave it, whether they are open or not,
        // and stays in the middle of the page.
        x: T.fixed ? 0 : stage.x + Math.round((stage.width - width) / 2)
        y: T.fixed ? (T.playerTop ? 0 : win.height - height)
                   : stage.y + (T.playerTop ? T.header : stage.height - height - T.pad)
        width: T.fixed ? win.width : win.width - side.railWidth - T.gap * (T.sidebarRight ? 2 : 1)
            - T.margin * 2 - Math.round(Math.round(panel.fullWidth) * panel.beside)
        height: T.dock
        sourceComponent: win.playbackControls
    }
    Item {
        id: panel
        objectName: "rightPanel"
        readonly property real fullWidth: Math.min(win.width * 0.31, 310)
        property real reveal: n.panel ? 1 : 0
        property real docked: win.width > 1120 ? 1 : 0
        // In a small window the panel lies over the page, inside its rim and clear of the player. It
        // gets there first, before the page takes its place back.
        readonly property real lift: Math.min(1, (1 - docked) * 2)
        readonly property real beside: Math.min(1, docked * 2)
        readonly property int rim: 6
        readonly property int above: T.playerTop && T.playerSpace ? T.header + T.playerSpace + T.pad
            : win.pageAbove + rim
        readonly property int below: !T.playerTop && T.playerSpace ? T.playerSpace + T.pad + 2 * T.gap
            : win.pageBelow + rim
        readonly property real reservedWidth: Math.round(width * beside)
        // How much of the page it covers.
        readonly property real covering: Math.round((width + rim * reveal) * (1 - beside))
        anchors.right: parent.right
        anchors.rightMargin: (T.sidebarRight ? side.width : 0) + Math.round((T.gap + rim) * lift)
        y: Math.round((win.shellTop + above) * lift)
        height: win.height - y - Math.round((win.height - win.shellTop - win.shellHeight + below) * lift)
        width: Math.round(fullWidth * reveal)
        visible: width > 0 && !win.immersive
        opacity: 1 - lift * (1 - reveal)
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
        SidePanel {
            objectName: "panelSurface"
            width: Math.round(panel.fullWidth)
            height: parent.height
            lift: panel.lift
            tones: columnArt.tones.panel
            // A fixed player covers one end of the column.
            above: Math.round(win.shellTop * (1 - panel.lift))
            pageGap: win.pageAbove
            below: Math.round((win.height - win.shellTop - win.shellHeight) * (1 - panel.lift))
        }
    }
    // With navigation on the right, the two columns touch. The line between them is gone before the
    // end of a fixed player: the tint of one turns into that of the other.
    DockLight {
        id: joint
        readonly property color tone: sideSurface.toneAt(y + height / 2)
        visible: T.fixed && T.sidebarRight && panel.visible && pane.accelerated && opacity > 0
        opacity: side.reveal * panel.beside
        x: side.x - width
        y: T.playerTop ? 0 : win.height - height
        width: panel.width
        height: T.dock
        drifts: false
        tones: ({left: Qt.alpha(tone, 0), right: tone})
    }
    Component {
        id: preferences
        Preferences { glass: pane }
    }
    Component {
        id: welcome
        WelcomePage {}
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
        HomePage { colors: pane.colors }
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
    ClickFocus {
        id: clicks
        rest: immersiveLoader.item as Item ?? stage
        // One tooltip serves the whole window. It shows names of the source as they are written.
        Component.onCompleted: (ToolTip.toolTip.contentItem as Text).textFormat = Text.PlainText
        // The side buttons of a mouse. A finger has none, and would go back with every tap.
        TapHandler {
            enabled: win.windowShortcutsEnabled && !win.menuOpen
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            acceptedButtons: Qt.BackButton | Qt.ForwardButton
            onTapped: (point, button) => n.back(button === Qt.ForwardButton)
        }
    }
    SongDrag {
        id: songDrag
        anchors.fill: parent
        z: 2
        visible: !win.immersive
        page: content.item as Item
        column: side
        playlists: sideContent.playlists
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
                n.showQueue();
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
                n.showQueue();
                break;
            case 5:
                n.visit("search", {}, "a");
                break;
            case 6:
                n.visit("settings");
                break;
            case 7:
                n.outputWanted(null);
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
