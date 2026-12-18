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
    readonly property bool split: (words || loading || queue) && !focused
    readonly property bool controls: awake || card.busy || overModes.hovered
        || overExit.hovered || mediaMenu.visible || keyboard
    readonly property string trackKey: n.now.key || ""
    // Restarting a timer stops it for an instant, so its running state would flicker.
    property bool awake: true
    property bool keyboard: false
    property bool queue: false
    property bool lyricsFocus: false
    readonly property real inset: Math.min(width, height) * 0.035

    function wake() {
        awake = true;
        idle.restart();
    }
    function toggleLyrics() {
        win.showWords = queue || !win.showWords;
        queue = false;
        lyricsFocus = false;
        wake();
    }
    onTrackKeyChanged: {
        wake();
        card.trackChanged();
    }
    onWordsChanged: if (words && T.fast)
        wordsFade.restart()
    onQueueChanged: wake()
    onFocusedChanged: if (words && T.fast)
        wordsFade.restart()
    onVisibleChanged: if (visible) wake()
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Space && n.canPlay) {
            n.cmd(Source.Toggle);
            event.accepted = true;
        }
        wake();
    }
    Shortcut {
        sequence: "Escape"
        enabled: !sourcePrompt.blocking && !mediaMenu.visible && !card.choosing
        onActivated: win.exitImmersive()
    }
    Shortcut {
        sequence: "Ctrl+L"
        enabled: n.canLyrics && !sourcePrompt.blocking && !card.choosing && !mediaMenu.visible
        onActivated: view.toggleLyrics()
    }
    Connections {
        target: win
        function onActiveFocusItemChanged() {
            view.keyboard = !!win.activeFocusItem?.visualFocus;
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
        stacked: view.stacked
        lyricsFocus: view.focused
        cardArea: Qt.rect(card.x, card.y, card.width, card.height)
        cardRadius: card.radius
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
            width: parent.width
            text: n.now.artist || ""
            textFormat: Text.PlainText
            horizontalAlignment: Text.AlignHCenter
            color: "white"
            opacity: 0.72
            font.pixelSize: T.heading
        }
    }

    Item {
        readonly property bool centre: view.focused || view.stacked
        // Lines and rows keep a gutter for the keyboard cursor, outside the column of text.
        width: parent.width * (centre ? 0.82 : 0.39) + 2 * T.pad
        x: parent.width * (centre ? 0.09 : 0.555) - T.pad
        y: view.stacked && !view.focused ? parent.height * 0.43 : view.inset + T.row
        height: parent.height - y - view.inset - T.row - T.pad
            - (centre ? card.fullHeight : 0)
        LyricsPanel {
            anchors.fill: parent
            visible: view.words
            immersive: true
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
            sourceComponent: ImmersiveQueue {
                objectName: "immersiveQueue"
                pointing: view.controls
                onMovementStarted: view.wake()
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

    component Glass: Rectangle {
        color: Qt.rgba(0.05, 0.052, 0.06, 0.5)
        border.color: Qt.rgba(1, 1, 1, 0.16)
        radius: T.radius * 1.6
    }
    ImmersiveCard {
        id: card
        objectName: "immersiveCard"
        open: view.controls
        glass: backdrop.frosted
        overArtwork: backdrop.hasArt
        width: Math.min(460, view.width * (view.stacked ? 0.9 : 0.46))
        x: (parent.width * (view.stacked || view.focused ? 1 : 0.5) - width) / 2
        Behavior on x { NumberAnimation { duration: T.slow; easing.type: T.curve } }
        y: parent.height - height - view.inset
    }
    Glass {
        x: view.stacked || view.focused ? (parent.width - width) / 2 : parent.width * 0.75 - width / 2
        y: (view.stacked || view.focused ? card.y - T.gap : parent.height - view.inset) - height
        width: switches.implicitWidth + T.gap
        border.width: 0
        // Without a split view the switcher can sit on the sharp artwork.
        color: view.split || view.focused ? T.shade : Qt.rgba(0.05, 0.052, 0.06, 0.82)
        height: T.row + T.gap
        opacity: view.controls ? 1 : 0
        visible: opacity > 0 && (n.canQueue || n.canLyrics)
        Behavior on opacity { NumberAnimation { duration: T.fast } }
        HoverHandler { id: overModes }
        Row {
            id: switches
            anchors.centerIn: parent
            ActionButton {
                objectName: "immersiveQueueButton"
                visible: n.canQueue
                glyph: "audio-lines"
                active: view.queue
                tint: active ? T.text : T.dim
                hint: active ? qsTr("Hide queue") : qsTr("Show queue")
                onClicked: view.queue = !view.queue
            }
            ActionButton {
                objectName: "immersiveWordsButton"
                visible: n.canLyrics
                glyph: "mic-vocal"
                active: win.showWords && !view.queue
                tint: active ? T.text : T.dim
                hint: active ? qsTr("Hide lyrics (Ctrl+L)") : qsTr("Show lyrics (Ctrl+L)")
                onClicked: view.toggleLyrics()
            }
            ActionButton {
                objectName: "immersiveFocusButton"
                visible: view.words
                glyph: "lyrics-focus"
                active: view.focused
                tint: active ? T.text : T.dim
                hint: active ? qsTr("Show artwork and lyrics") : qsTr("Focus on lyrics")
                onClicked: view.lyricsFocus = !view.lyricsFocus
            }
        }
    }
    ActionButton {
        id: exit
        objectName: "exitImmersive"
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: view.inset
        glyph: "x"
        background: Glass {
            // Only the text beside the artwork leaves this corner dark.
            readonly property real density: view.focused || (view.split && !view.stacked) ? 0.24 : 0.6
            radius: T.pill
            color: Qt.rgba(0.05, 0.052, 0.06, exit.hovered ? density + 0.2 : density)
            border.width: exit.visualFocus ? T.border : 0
            border.color: T.focusRing
        }
        hint: qsTr("Exit fullscreen player (Esc)")
        opacity: view.controls ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: T.fast } }
        HoverHandler { id: overExit }
        onClicked: win.exitImmersive()
    }
}
