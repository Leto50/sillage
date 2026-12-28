import Sillage 1.0
import QtQuick

Item {
    id: view
    objectName: "immersivePlayer"
    readonly property bool stacked: width < height * 1.16
    readonly property bool words: win.showWords && n.canLyrics && !queue
        && (lyrics.status === Lyrics.Synced || lyrics.status === Lyrics.Plain)
    readonly property bool focused: (words || loading && !queue) && lyricsFocus
    readonly property bool loading: win.showWords && n.canLyrics && lyrics.status === Lyrics.Loading
    // The lyrics are on, and this song has none.
    readonly property bool wordless: win.showWords && n.canLyrics && !queue && !loading && !!verses.absence
    // The user has asked for the lyrics of this song, and gets an answer in any case.
    property bool asked: false
    onWordlessChanged: Qt.callLater(answer)
    readonly property bool split: (words || loading || queue) && !focused
    readonly property bool controls: awake || card.busy || overModes.hovered
        || overCorner.hovered || win.menuOpen || keyboard || !!n.mover
    readonly property string trackKey: n.now.key || ""
    // Restarting a timer stops it for an instant, so its running state would flicker.
    property bool awake: true
    // Tab has outlined one of the controls.
    readonly property bool keyboard: !!win.activeFocusItem?.visualFocus
    property bool queue: false
    property bool lyricsFocus: false
    readonly property real inset: Math.min(width, height) * 0.035
    // The row of the corner, up to its first control. A message stays where it is when they hide.
    readonly property rect freeRow: Qt.rect(0, inset, width - inset - leave.width - T.gap - time.width, T.row)

    // The glass of a small control, where the scene draws it.
    function pane(item, group, opacity) {
        const origin = group === view ? Qt.point(0, 0) : Qt.point(group.x, group.y);
        return {
            area: Qt.rect(origin.x + item.x, origin.y + item.y, item.width, item.height),
            radius: item.round,
            opacity: item.visible ? opacity : 0
        };
    }
    function wake() {
        awake = true;
        idle.restart();
    }
    function toggleLyrics() {
        const wanted = queue || wordless || !win.showWords;
        asked = wanted;
        if (wordless && lyrics.status === Lyrics.Failed)
            lyrics.retry();
        win.showWords = wanted;
        queue = false;
        lyricsFocus = false;
        Qt.callLater(answer);
        wake();
    }
    function answer() {
        if (!asked || !wordless)
            return;
        asked = false;
        n.alert(verses.absence);
    }
    onTrackKeyChanged: {
        asked = false;
        wake();
        card.trackChanged();
    }
    onWordsChanged: if (words) {
        asked = false;
        if (T.fast)
            wordsFade.restart();
    }
    onQueueChanged: wake()
    onFocusedChanged: if (words && T.fast)
        wordsFade.restart()
    onVisibleChanged: if (visible) wake()
    Keys.forwardTo: [clicks]
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Space && n.canPlay) {
            n.cmd(Source.Toggle);
            event.accepted = true;
        }
        wake();
    }
    Shortcut {
        sequence: "Escape"
        enabled: !sourcePrompt.blocking && !win.menuOpen && !playlistDialogs.active && !n.mover
        onActivated: win.exitImmersive()
    }
    Shortcut {
        sequence: "Ctrl+L"
        enabled: n.canLyrics && !sourcePrompt.blocking && !win.menuOpen && !playlistDialogs.active
        onActivated: view.toggleLyrics()
    }
    Connections {
        target: win
        function onActiveFocusItemChanged() {
            wake();
        }
    }
    HoverHandler {
        cursorShape: view.controls ? undefined : Qt.BlankCursor
        readonly property point location: point.position
        onLocationChanged: wake()
    }
    TapHandler {
        onTapped: wake()
    }
    Timer {
        id: idle
        objectName: "immersiveIdle"
        interval: 3500
        running: true
        onTriggered: view.awake = false
    }

    ImmersiveArtwork {
        id: backdrop
        objectName: "immersiveArtwork"
        anchors.fill: parent
        art: n.now.art || ""
        split: view.split
        veiled: view.focused
        // Above the title card, so that nothing covers the artwork at rest.
        area: view.stacked
            ? Qt.rect(view.inset, view.inset, width - 2 * view.inset, text.y - 2.5 * view.inset)
            : Qt.rect(view.inset, view.inset, width / 2 - 2 * view.inset, height - 3 * view.inset - card.restingHeight)
        heading: view.stacked ? Qt.vector2d(0, 1) : Qt.vector2d(1, 0)
        cardArea: Qt.rect(card.x, card.y, card.width, card.height)
        cardRadius: card.radius
        panes: [view.pane(switcher, view, switcher.opacity), ...[time, leave].map(item =>
            view.pane(item, corner, corner.opacity))]
    }
    // Keep an identity for tracks that have no image.
    Column {
        visible: !backdrop.hasArt && !view.focused
        width: parent.width * (view.split && !view.stacked ? 0.42 : 0.84)
        x: (parent.width * (view.split && !view.stacked ? 0.5 : 1) - width) / 2
        y: (parent.height * (view.split && view.stacked ? 0.5 : 1) - height) / 2
        spacing: T.gap
        LabelText {
            width: parent.width
            text: n.now.title || qsTr("Nothing playing")
            textFormat: Text.PlainText
            horizontalAlignment: Text.AlignHCenter
            color: "white"
            font.pixelSize: Math.min(view.height * 0.062, width * 0.09)
            font.bold: true
            wrapMode: Text.Wrap
            maximumLineCount: 3
        }
        LabelText {
            objectName: "immersiveCredit"
            width: parent.width
            text: [n.now.artist, T.version(n.now)].filter(Boolean).join("  ·  ")
            textFormat: Text.PlainText
            horizontalAlignment: Text.AlignHCenter
            color: "white"
            opacity: 0.72
            font.pixelSize: T.heading
        }
    }

    Item {
        id: text
        readonly property bool centre: view.focused || view.stacked
        // Lines and rows keep a gutter for the keyboard cursor, outside the column of text.
        width: parent.width * (centre ? 0.82 : 0.39) + 2 * T.pad
        x: parent.width * (centre ? 0.09 : 0.555) - T.pad
        y: view.stacked && !view.focused ? parent.height * 0.43 : view.inset + T.row
        height: parent.height - y - view.inset - T.row - T.pad
            - (centre ? card.fullHeight : 0)
        ImmersiveLyrics {
            id: verses
            anchors.fill: parent
            visible: view.words
            pointing: view.controls
            typeSize: Math.round(Math.max(T.heading, Math.min(view.height * 0.057, width / 13, 74)))
            NumberAnimation on opacity {
                id: wordsFade
                running: false
                from: 0
                to: 1
                duration: T.slow ? T.slow * 2 : T.fast
                easing.type: T.curve
            }
        }
        Loader {
            active: view.queue
            anchors.fill: parent
            // Keep the durations near the titles on wide screens.
            anchors.rightMargin: Math.max(0, parent.width - T.track * 11)
            anchors.topMargin: view.stacked ? 0 : T.pad
            sourceComponent: ImmersiveQueue {
                objectName: "immersiveQueue"
                pointing: view.controls
                onScrolled: view.wake()
                NumberAnimation on opacity {
                    running: T.fast > 0
                    from: 0
                    to: 1
                    duration: T.slow ? T.slow * 2 : T.fast
                    easing.type: T.curve
                }
            }
        }
    }

    // The scene draws the glass of every control. Without a shader or blur they need a fill.
    component Glass: Rectangle {
        property color fill
        readonly property real round: radius
        color: backdrop.frosted ? "transparent" : fill
    }
    ImmersiveCard {
        id: card
        objectName: "immersiveCard"
        open: view.controls
        glass: backdrop.frosted
        overArtwork: backdrop.hasArt
        width: Math.min(420, view.width * (view.stacked ? 0.9 : 0.46))
        x: (parent.width * (view.stacked || view.focused ? 1 : 0.5) - width) / 2
        Behavior on x { NumberAnimation { duration: T.slow; easing.type: T.curve } }
        y: parent.height - height - view.inset
    }
    Glass {
        id: switcher
        x: view.stacked || view.focused ? (parent.width - width) / 2 : parent.width * 0.75 - width / 2
        y: (view.stacked || view.focused ? card.y - T.gap : parent.height - view.inset) - height
        width: switches.implicitWidth + T.gap
        radius: T.radius * 1.6
        // Dark enough for an accent that shows the open view. Without a split view the switcher can
        // sit on the sharp artwork.
        fill: Qt.rgba(0.05, 0.052, 0.06, view.split || view.focused ? 0.38 : 0.82)
        height: T.row + T.gap
        opacity: view.controls ? 1 : 0
        visible: opacity > 0 && (n.canQueue || n.canLyrics)
        Behavior on opacity { NumberAnimation { duration: T.fast } }
        HoverHandler { id: overModes }
        Row {
            id: switches
            anchors.centerIn: parent
            spacing: T.apart
            ActionButton {
                objectName: "immersiveQueueButton"
                visible: n.canQueue
                glyph: "audio-lines"
                active: view.queue
                tint: active ? T.mark : T.dim
                hint: active ? qsTr("Hide queue") : qsTr("Show queue")
                onClicked: view.queue = !view.queue
            }
            ActionButton {
                objectName: "immersiveWordsButton"
                visible: n.canLyrics
                glyph: "mic-vocal"
                active: win.showWords && !view.queue && !view.wordless
                tint: active ? T.mark : T.dim
                opacity: view.wordless ? T.muted : 1
                hint: view.wordless ? verses.absence
                    : active ? qsTr("Hide lyrics (Ctrl+L)") : qsTr("Show lyrics (Ctrl+L)")
                onClicked: view.toggleLyrics()
            }
            ActionButton {
                objectName: "immersiveFocusButton"
                visible: view.words
                glyph: "lyrics-focus"
                active: view.focused
                tint: active ? T.mark : T.dim
                hint: active ? qsTr("Show artwork and lyrics") : qsTr("Focus on lyrics")
                onClicked: view.lyricsFocus = !view.lyricsFocus
            }
        }
    }
    // Everything in the corner shares one line, one tint and one fate.
    Row {
        id: corner
        readonly property bool shown: opacity > 0
        // A stacked view keeps this corner on the sharp artwork. In a narrow split view it only
        // reaches the edge of it.
        readonly property real shade: view.focused ? 0 : view.stacked ? 0.82 : view.split && x < view.width / 2 ? 0.6 : 0
        property color fill: Qt.alpha(switcher.fill, Math.max(shade, switcher.fill.a))
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: view.inset
        spacing: T.gap
        opacity: view.controls ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: T.fast } }
        Behavior on fill { ColorAnimation { duration: T.fast } }
        HoverHandler { id: overCorner }
        Glass {
            id: time
            objectName: "immersiveTime"
            width: timeLeft.implicitWidth
            height: T.row
            radius: T.pill
            fill: corner.fill
            visible: corner.shown && !timeLeft.empty
            TimeLeft { id: timeLeft }
        }
        GlassButton {
            id: leave
            objectName: "exitImmersive"
            fill: backdrop.frosted ? "transparent" : corner.fill
            glyph: "x"
            hint: qsTr("Exit fullscreen player (Esc)")
            onClicked: win.exitImmersive()
        }
    }
}
