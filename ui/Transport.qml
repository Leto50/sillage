import Sillage 1.0
import QtQuick
import QtQuick.Layouts

RowLayout {
    spacing: 0
    ActionButton {
        visible: n.canShuffle
        glyph: "shuffle"
        active: player.state.shuffle
        hint: qsTr("Shuffle")
        onClicked: n.cmd(Source.Shuffle, active ? 0 : 1)
    }
    ActionButton {
        enabled: n.canPlay
        glyph: "skip-back"
        hint: qsTr("Previous track")
        onClicked: n.cmd(Source.Previous)
    }
    ActionButton {
        enabled: n.canPlay
        readonly property bool canPause: n.demo || player.state.canPause
        glyph: player.state.pending ? "pause" : !n.playing ? "play" : canPause ? "pause" : "stop"
        size: T.heading + 4
        hint: player.state.pending ? qsTr("Cancel pending playback")
            : !n.playing ? qsTr("Play") : canPause ? qsTr("Pause") : qsTr("Stop playback")
        onClicked: n.cmd(Source.Toggle)
    }
    ActionButton {
        enabled: n.canPlay
        glyph: "skip-forward"
        hint: qsTr("Next track")
        onClicked: n.cmd(Source.Next)
    }
    ActionButton {
        visible: n.canPlay && player.supports(Source.Repeating)
        glyph: player.state.repeat === 2 ? "repeat-1" : "repeat"
        active: player.state.repeat !== 0
        hint: qsTr("Repeat")
        onClicked: n.cmd(Source.RepeatMode, player.state.repeat === 1 ? 2 : active ? 0 : 1)
    }
}
