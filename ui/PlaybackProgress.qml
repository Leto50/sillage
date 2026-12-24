import Sillage 1.0
import QtQuick
import QtQuick.Layouts

GridLayout {
    id: bar
    // Give the slider the whole width and put the times under it.
    property bool stacked: false
    // The times stand at the ends of the line, or else beside the slider.
    property bool spread: stacked
    readonly property int elapsed: progress.pressed ? progress.value : n.demo ? 62 : player.position
    Layout.fillWidth: true
    columnSpacing: T.gap + 4
    rowSpacing: 0
    // Beside the bar, both times take the same room, so that it stays in the middle and does not move
    // with them.
    TextMetrics {
        id: longest
        text: "−00:00"
        font.family: T.family
        font.pixelSize: T.small
    }
    readonly property int side: stacked ? 0 : Math.ceil(longest.advanceWidth)
    LabelText {
        Layout.row: bar.stacked ? 1 : 0
        Layout.column: 0
        Layout.minimumWidth: bar.side
        horizontalAlignment: bar.spread ? Text.AlignLeft : Text.AlignRight
        text: T.clock(bar.elapsed)
        font.pixelSize: T.small
        color: T.dim
    }
    Scrub {
        id: progress
        objectName: "progressSlider"
        Layout.row: 0
        Layout.column: bar.stacked ? 0 : 1
        Layout.columnSpan: bar.stacked ? 3 : 1
        Layout.fillWidth: true
        anchored: true
        enabled: n.canPlay && player.supports(Source.Seeking) && to > 0
        to: n.now.duration || 0
        value: n.demo ? 62 : player.position
        stepSize: 5
        // The standard bar stays until the source supplies an envelope for this track.
        envelope: T.theme.progressStyle === "waveform"
            && analysis.waveformStatus === Analysis.Ready && analysis.waveformRevision >= 0
            ? analysis.peaks(envelopeSlots) : []
        Accessible.name: qsTr("Playback position")
        Accessible.description: waveform
            ? qsTr("Loudness waveform from %1").arg(analysis.waveformSource) : ""
        onCommit: number => n.cmd(Source.Seek, number)
    }
    LabelText {
        objectName: "remainingTime"
        Layout.row: bar.stacked ? 1 : 0
        Layout.column: 2
        Layout.minimumWidth: bar.side
        Layout.alignment: Qt.AlignRight
        horizontalAlignment: bar.spread ? Text.AlignRight : Text.AlignLeft
        // A station has no end.
        text: n.now.duration ? "−" + T.clock(n.now.duration - bar.elapsed) : n.now.title ? "" : T.clock(0)
        font.pixelSize: T.small
        color: T.dim
    }
}
