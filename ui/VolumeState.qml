import QtQuick

// The volume of the output that plays. The controls and the key share it, so that they agree on the
// level that was asked for and on the one that comes back after a silence.
QtObject {
    id: volume
    property bool usable: false
    property string output: ""
    // The level of the output, or -1 when it has none.
    property int reported: -1
    // What the user asks for, until the source has had the time to answer. It is -1 otherwise.
    property real aim: -1
    // The level that the source received last.
    property int asked: -1
    readonly property int level: Math.max(0, aim < 0 ? reported : Math.round(aim))
    // The latest level that each output kept, silence apart. The steps on the way to it are not there.
    property var kept: ({})
    signal wanted(int to)

    // The output and its level change together, but one after the other.
    onReportedChanged: Qt.callLater(keep)
    onAimChanged: if (aim < 0)
        Qt.callLater(keep)
    onOutputChanged: {
        aim = -1;
        Qt.callLater(keep);
    }

    function keep() {
        if (aim < 0 && level > 0)
            kept = Object.assign({}, kept, {[output]: level});
    }
    // Silence, or the level that the output had before it.
    function mute() {
        if (!usable)
            return;
        if (level > 0)
            kept = Object.assign({}, kept, {[output]: level});
        change(level > 0 ? 0 : kept[output] ?? 65);
    }
    function change(to) {
        aim = asked = to;
        settling.restart();
        wanted(to);
    }
    function turn(change) {
        if (aim < 0)
            asked = reported;
        aim = Math.max(0, Math.min(100, (aim < 0 ? reported : aim) + change));
        settling.restart();
        if (!pace.running)
            send();
    }
    function send() {
        if (!usable || aim < 0 || level === asked)
            return;
        asked = level;
        wanted(level);
        pace.start();
    }
    // A wheel turns faster than a source can follow.
    property Timer pace: Timer {
        interval: 100
        onTriggered: volume.send()
    }
    property Timer settling: Timer {
        interval: 1000
        onTriggered: volume.aim = -1
    }
}
