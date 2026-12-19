import QtQuick

// How much music is left, when it ends, and the switch that stops it after the current track.
Row {
    id: bar
    readonly property bool armed: !!n.stopsAfterCurrent
    readonly property int current: n.now.duration || 0
    readonly property int elapsed: n.demo ? 62 : player.position
    // Zero while a part of it is unknown.
    readonly property int remaining: current <= 0 || !armed && n.upcomingTime < 0 ? 0
        : Math.max(0, current - elapsed) + (armed ? 0 : n.upcomingTime)
    readonly property bool partial: !armed && n.upcomingPartial
    // A repeated queue never ends.
    readonly property bool endless: !armed && !n.demo && player.state.repeat !== 0
    // Not every output can stop by itself.
    readonly property bool sleeps: n.stopsAfterCurrent !== undefined
    readonly property bool empty: !remaining && !sleeps
    property double end: 0
    // The position is a whole second, so the end moves back and forth by as much. Ignore that, or
    // the displayed minute could flicker.
    function follow() {
        const next = Date.now() + remaining * 1000;
        if (Math.abs(next - end) >= 5000)
            end = next;
    }
    onRemainingChanged: follow()
    Component.onCompleted: {
        follow();
        player.measureQueue(true);
    }
    Component.onDestruction: player.measureQueue(false)
    // Without a playback, the end moves away.
    Timer {
        running: bar.visible && !n.playing
        interval: 5000
        repeat: true
        triggeredOnStart: true
        onTriggered: bar.follow()
    }

    height: T.row
    leftPadding: remaining ? T.pad : 0
    rightPadding: sleeps ? 0 : T.pad
    spacing: T.gap
    Image {
        visible: !!bar.remaining
        anchors.verticalCenter: parent.verticalCenter
        source: "../assets/icons/clock.svg"
        sourceSize: Qt.size(T.icon - 2, T.icon - 2)
        opacity: 0.72
    }
    LabelText {
        objectName: "timeLeft"
        visible: !!bar.remaining
        height: parent.height
        text: T.span(bar.remaining) + (bar.partial ? "+" : "")
        font.weight: Font.Medium
        Accessible.name: qsTr("Time left: %1").arg(text)
    }
    LabelText {
        objectName: "timeEnd"
        visible: !!bar.remaining && !bar.partial && !bar.endless
        height: parent.height
        text: "→ " + new Date(bar.end).toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
        color: T.dim
        Accessible.name: qsTr("Ends at %1").arg(text.slice(2))
    }
    ActionButton {
        id: sleep
        objectName: "stopAfterCurrent"
        visible: bar.sleeps
        enabled: n.canStopAfterCurrent
        glyph: "moon-z"
        active: bar.armed
        hint: active ? qsTr("Keep playing after this track") : qsTr("Stop after this track")
        // Fills the round end of its container.
        background: Rectangle {
            radius: T.pill
            color: sleep.hovered ? T.hover : "transparent"
            border.width: sleep.visualFocus ? T.border : 0
            border.color: T.focusRing
        }
        onClicked: n.stopAfterCurrent(!active)
    }
}
