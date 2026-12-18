import Sillage 1.0
import QtQuick
import QtQuick.Layouts

GridLayout {
    id: bar
    // Give the slider the whole width and put the times under it.
    property bool stacked: false
    readonly property int elapsed: progress.pressed ? progress.value : n.demo ? 62 : player.position
    Layout.fillWidth: true
    Layout.leftMargin: stacked ? 0 : T.gap
    Layout.rightMargin: stacked ? 0 : T.gap
    columnSpacing: T.gap
    rowSpacing: 0
    LabelText {
        Layout.row: bar.stacked ? 1 : 0
        Layout.column: 0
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
        anchored: bar.stacked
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
        Layout.row: bar.stacked ? 1 : 0
        Layout.column: 2
        Layout.alignment: Qt.AlignRight
        text: bar.stacked && n.now.duration ? "−" + T.clock(n.now.duration - bar.elapsed)
            : T.clock(n.now.duration)
        font.pixelSize: T.small
        color: T.dim
    }
}
