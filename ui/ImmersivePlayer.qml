import Sillage 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: view
    objectName: "immersivePlayer"
    readonly property bool stacked: width < height * 1.16
    readonly property bool words: win.showWords && n.canLyrics && !queue
        && (lyrics.status === Lyrics.Synced || lyrics.status === Lyrics.Plain)
    readonly property bool focused: (words || loading && !queue) && lyricsFocus
    readonly property bool loading: win.showWords && n.canLyrics && lyrics.status === Lyrics.Loading
    readonly property bool split: (words || loading || queue) && !focused
    readonly property bool controls: idle.running || overCard.hovered || overModes.hovered
        || overExit.hovered || mediaMenu.visible || outputs.visible || keyboard
    readonly property string trackKey: n.now.key || ""
    property bool keyboard: false
    property bool queue: false
    property bool lyricsFocus: false
    readonly property real inset: Math.min(width, height) * 0.035

    function toggleLyrics() {
        win.showWords = queue || !win.showWords;
        queue = false;
        lyricsFocus = false;
        idle.restart();
    }
    onTrackKeyChanged: {
        idle.restart();
        if (T.fast)
            titleFade.restart();
    }
    onWordsChanged: if (words && T.fast)
        wordsFade.restart()
    onQueueChanged: idle.restart()
    onFocusedChanged: if (words && T.fast)
        wordsFade.restart()
    onVisibleChanged: if (visible) idle.restart()
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Space && n.canPlay) {
            n.cmd(Source.Toggle);
            event.accepted = true;
        }
        idle.restart();
    }
    Shortcut {
        sequence: "Escape"
        enabled: !sourcePrompt.blocking && !mediaMenu.visible && !outputs.visible
        onActivated: win.exitImmersive()
    }
    Shortcut {
        sequence: "Ctrl+L"
        enabled: n.canLyrics && !sourcePrompt.blocking && !outputs.visible && !mediaMenu.visible
        onActivated: view.toggleLyrics()
    }
    Connections {
        target: win
        function onActiveFocusItemChanged() {
            view.keyboard = !!win.activeFocusItem?.visualFocus;
            idle.restart();
        }
    }
    HoverHandler {
        cursorShape: view.controls ? undefined : Qt.BlankCursor
        readonly property point location: point.position
        onLocationChanged: idle.restart()
    }
    TapHandler {
        onTapped: idle.restart()
    }
    Timer {
        id: idle
        objectName: "immersiveIdle"
        interval: 3500
        running: true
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
            - (centre ? header.height + buttons.implicitHeight + T.pad : 0)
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
            sourceComponent: QueuePanel {
                immersive: true
                pointing: view.controls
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
    Glass {
        id: card
        objectName: "immersiveCard"
        width: Math.min(460, view.width * (view.stacked ? 0.9 : 0.46))
        x: (parent.width * (view.stacked || view.focused ? 1 : 0.5) - width) / 2
        Behavior on x { NumberAnimation { duration: T.slow; easing.type: T.curve } }
        y: parent.height - height - view.inset
        height: header.height + T.pad + buttons.implicitHeight * reveal
        clip: true
        // Nothing softens the artwork behind the card without the shader.
        color: Qt.rgba(0.05, 0.052, 0.06, backdrop.frosted ? 0.46 : 0.9)
        property real reveal: view.controls ? 1 : 0
        Behavior on reveal { NumberAnimation { duration: T.slow; easing.type: T.curve } }
        HoverHandler { id: overCard }
        Keys.forwardTo: [context]
        MediaContext {
            id: context
            entry: n.now
        }
        RowLayout {
            id: header
            x: T.pad
            y: T.gap
            width: parent.width - T.pad - T.gap
            height: T.track - T.gap
            spacing: T.gap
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
                LabelText {
                    Layout.fillWidth: true
                    text: n.now.title || qsTr("Nothing playing")
                    textFormat: Text.PlainText
                    font.pixelSize: T.body + 2
                    font.weight: Font.DemiBold
                }
                MediaCredits {
                    Layout.fillWidth: true
                    entry: n.withMediaDetails(n.now)
                    showAlbum: true
                    fontSize: T.body
                }
            }
            MediaActions {
                entry: n.now
                alwaysShowMenu: true
            }
        }
        ColumnLayout {
            id: buttons
            objectName: "immersiveControls"
            x: T.gap
            y: T.gap + header.height
            width: parent.width - T.pad
            spacing: T.gap / 2
            opacity: card.reveal
            visible: opacity > 0
            PlaybackProgress {}
            RowLayout {
                Layout.fillWidth: true
                spacing: 0
                Transport {}
                Item { Layout.fillWidth: true }
                VolumeControl {
                    visible: player.supports(Source.VolumeControl)
                    sliderWidth: Math.min(94, card.width * 0.19)
                }
                ActionButton {
                    id: outputButton
                    visible: n.canOutput
                    glyph: player.state.local ? "monitor" : "speaker"
                    hint: player.state.device || qsTr("Audio output")
                    onClicked: outputs.open()
                    Popup {
                        id: outputs
                        width: Math.min(320, view.width - T.margin)
                        height: Math.min(330, view.height * 0.5)
                        x: outputButton.width - width
                        y: -height - T.gap
                        modal: true
                        focus: true
                        padding: T.pad
                        background: Glass { color: T.surface }
                        contentItem: OutputList { onSelected: outputs.close() }
                    }
                }
            }
        }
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
            // The portrait layout puts the sharp artwork under this corner.
            readonly property real density: view.stacked && !view.focused ? 0.6 : 0.24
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
