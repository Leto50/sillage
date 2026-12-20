import Sillage 1.0
import QtQuick
import QtQuick.Layouts

RowLayout {
    id: transport
    // Larger, evenly spaced buttons for the fullscreen player.
    property bool roomy: false
    property int buttonWidth: T.row
    readonly property int skip: roomy ? T.heading + 4 : T.icon
    spacing: roomy ? T.pad * 1.5 : 0
    component Step: ActionButton {
        size: transport.skip
        implicitWidth: transport.roomy ? T.row + T.gap / 2 : transport.buttonWidth
        implicitHeight: transport.roomy ? implicitWidth : T.row
    }
    component Mode: ActionButton {
        implicitWidth: transport.buttonWidth
        tint: active ? T.mark : T.dim
    }
    Mode {
        visible: n.canShuffle
        glyph: "shuffle"
        active: player.state.shuffle
        hint: qsTr("Shuffle")
        onClicked: n.cmd(Source.Shuffle, active ? 0 : 1)
    }
    Step {
        enabled: n.canPlay
        glyph: "skip-back"
        hint: qsTr("Previous track")
        onClicked: n.cmd(Source.Previous)
    }
    Step {
        enabled: n.canPlay
        primary: !transport.roomy
        implicitHeight: transport.roomy ? implicitWidth : transport.buttonWidth
        pill: !transport.roomy
        readonly property bool canPause: n.demo || player.state.canPause
        glyph: player.state.pending ? "pause" : !n.playing ? "play" : canPause ? "pause" : "stop"
        size: transport.roomy ? T.title : T.heading + 4
        hint: player.state.pending ? qsTr("Cancel pending playback")
            : !n.playing ? qsTr("Play") : canPause ? qsTr("Pause") : qsTr("Stop playback")
        onClicked: n.cmd(Source.Toggle)
    }
    Step {
        enabled: n.canPlay
        glyph: "skip-forward"
        hint: qsTr("Next track")
        onClicked: n.cmd(Source.Next)
    }
    Mode {
        visible: n.canPlay && player.supports(Source.Repeating)
        glyph: player.state.repeat === 2 ? "repeat-1" : "repeat"
        active: player.state.repeat !== 0
        hint: qsTr("Repeat")
        onClicked: n.cmd(Source.RepeatMode, player.state.repeat === 1 ? 2 : active ? 0 : 1)
    }
}
