import Sillage 1.0
import QtQuick
import QtQuick.Layouts

RowLayout {
    Layout.fillWidth: true
    Layout.leftMargin: T.gap
    Layout.rightMargin: T.gap
    spacing: T.gap
    LabelText {
        text: T.clock(progress.pressed ? progress.value : n.demo ? 62 : player.position)
        font.pixelSize: T.small
        color: T.dim
    }
    Scrub {
        id: progress
        objectName: "progressSlider"
        Layout.fillWidth: true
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
        text: T.clock(n.now.duration)
        font.pixelSize: T.small
        color: T.dim
    }
}
