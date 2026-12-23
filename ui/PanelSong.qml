import Sillage 1.0
import QtQuick
import QtQuick.Controls

// The song that plays, above what the right panel lists.
Control {
    id: song
    objectName: "panelSong"
    // Also tells the tempo and the key.
    property bool analysed: false
    readonly property int size: 43
    readonly property bool mediaTarget: true
    readonly property bool revealed: hover.hovered || context.focusWithin
    readonly property var details: n.withMediaDetails(n.now)

    implicitHeight: Math.max(size, words.height)
    focusPolicy: Qt.TabFocus
    background: Rectangle {
        visible: song.visualFocus
        anchors.fill: parent
        anchors.margins: -T.border * 4
        radius: T.radius
        color: "transparent"
        border.width: T.focusWidth
        border.color: T.focusRing
    }
    function toggle() {
        if (n.canPlay)
            n.cmd(Source.Toggle);
    }
    Accessible.role: Accessible.Button
    Accessible.name: qsTr("Toggle playback for %1").arg(n.now.title || "")
    Accessible.onPressAction: toggle()
    Keys.onReturnPressed: toggle()
    Keys.onEnterPressed: toggle()
    Keys.onSpacePressed: toggle()
    Keys.forwardTo: [context]
    HoverHandler {
        id: hover
        cursorShape: n.canPlay ? Qt.PointingHandCursor : undefined
    }
    MouseArea {
        anchors.fill: parent
        enabled: n.canPlay
        cursorShape: Qt.PointingHandCursor
        onClicked: song.toggle()
    }
    MediaContext {
        id: context
        entry: n.now
    }

    Cover {
        id: cover
        width: song.size
        corner: 8
        art: n.now.art || ""
        ActionButton {
            objectName: "panelToggle"
            property bool mediaTarget: true
            anchors.fill: parent
            visible: n.canPlay && (song.revealed || activeFocus)
            focusPolicy: Qt.TabFocus
            glyph: n.toggleGlyph
            size: 17
            hint: !n.playing ? qsTr("Play track") : n.canPause ? qsTr("Pause") : qsTr("Stop playback")
            tint: "white"
            background: Rectangle {
                radius: cover.radius
                color: Qt.rgba(0, 0, 0, 0.52)
                border.width: parent.visualFocus ? T.border : 0
                border.color: "white"
            }
            onClicked: song.toggle()
        }
    }
    Column {
        id: words
        anchors.left: cover.right
        anchors.leftMargin: 11
        anchors.right: overflow.visible ? overflow.left : parent.right
        // Two lines stand beside the middle of the cover.
        topPadding: 1
        LabelText {
            id: title
            objectName: "panelTitle"
            width: parent.width
            height: 22
            text: n.now.title || ""
            textFormat: Text.PlainText
            font.pixelSize: 15
            font.weight: T.semibold
            font.letterSpacing: -0.2
            HoverHandler { id: overTitle }
            ToolTip.visible: truncated && overTitle.hovered
            ToolTip.text: text
            ToolTip.delay: T.tooltipDelay
        }
        MediaCredits {
            width: parent.width
            height: 19
            entry: song.details
            fallback: T.kind(n.now.kind)
        }
        MusicalFacts {
            width: parent.width
            visible: song.analysed && !!summary
        }
    }
    ActionButton {
        id: overflow
        objectName: "mediaOverflow"
        property bool mediaTarget: true
        anchors.right: parent.right
        // In the column of the menus below.
        anchors.rightMargin: -(width - size) / 2
        y: (song.size - height) / 2
        width: 34
        height: width
        visible: mediaMenu.available(n.now) && (song.revealed || activeFocus)
        focusPolicy: Qt.TabFocus
        glyph: "ellipsis"
        size: 17
        hint: qsTr("Media actions")
        onClicked: mediaMenu.showFor(n.now, overflow)
    }
}
