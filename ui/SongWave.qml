import Sillage 1.0
import QtQuick
import QtQuick.Controls

// The loudness of a song from start to end, with its tempo and key. The bars seek while the song
// plays. What the source does not know leaves no trace.
Item {
    id: wave
    property QtObject colors: T
    required property var entry
    property bool current: false
    property real position: 0
    readonly property int status: trackAnalysis.waveformStatus
    readonly property bool ready: status === Analysis.Ready
    // A flat line keeps the place of the bars, unless the answer comes at once.
    readonly property bool awaited: status === Analysis.Loading && !patience.running
    readonly property bool drawn: ready || awaited
    readonly property bool seekable: ready && current && n.canPlay && entry.duration > 0
        && (n.demo || player.supports(Source.Seeking))
    readonly property bool told: !!(trackAnalysis.tempo || trackAnalysis.keyName || trackAnalysis.camelot)
    readonly property int space: 9
    visible: height > 0
    height: drawn || told ? implicitHeight : 0
    implicitHeight: under.y + under.height
    Behavior on height {
        enabled: T.fullMotion && !patience.running
        NumberAnimation {
            duration: T.slow
            easing.type: T.curve
        }
    }
    clip: true

    Timer {
        id: patience
        interval: 250
        running: true
    }
    onEntryChanged: patience.restart()

    component Fact: Row {
        id: fact
        property string label
        property string value
        visible: !!value
        spacing: 7
        Accessible.role: Accessible.StaticText
        Accessible.name: label + " " + value
        LabelText {
            text: fact.label
            color: wave.colors.dim
            font.pixelSize: T.cardCredit
        }
        LabelText {
            text: fact.value
            color: wave.colors.text
            font.pixelSize: T.cardCredit
            font.weight: T.semibold
        }
    }

    Item {
        id: bars
        width: parent.width
        height: wave.drawn ? T.tight ? 52 : 68 : 0
        Scrub {
            id: seek
            objectName: "trackWaveform"
            anchors.fill: parent
            visible: wave.seekable
            large: true
            colors: wave.colors
            to: wave.entry.duration || 0
            value: wave.position
            stepSize: 5
            envelope: visible && trackAnalysis.waveformRevision >= 0 ? trackAnalysis.peaks(envelopeSlots) : []
            Accessible.name: qsTr("Playback position")
            Accessible.description: qsTr("Loudness waveform from %1").arg(trackAnalysis.waveformSource)
            onCommit: number => n.cmd(Source.Seek, number)
        }
        WaveformBars {
            id: still
            objectName: "trackWaveformPreview"
            anchors.fill: parent
            visible: wave.drawn && !wave.seekable
            step: 5
            gap: 2
            rounded: true
            base: Qt.alpha(wave.colors.text, 0.36)
            fill: wave.colors.text
            values: !visible ? [] : wave.ready && trackAnalysis.waveformRevision >= 0
                ? trackAnalysis.peaks(slots) : Array(slots).fill(0)
            progress: wave.entry.duration ? wave.position / wave.entry.duration : 0
            Accessible.role: Accessible.Graphic
            Accessible.name: wave.ready ? qsTr("Loudness waveform from %1").arg(trackAnalysis.waveformSource)
                : qsTr("Loading the waveform…")
            HoverHandler { id: pointed }
            ToolTip.visible: pointed.hovered && wave.ready && n.canPlay
            ToolTip.text: qsTr("Play the track to seek in its waveform")
            ToolTip.delay: T.tooltipDelay
        }
    }
    Item {
        id: under
        y: wave.drawn ? bars.height + wave.space : 0
        width: parent.width
        height: facts.y + 20
        LabelText {
            visible: wave.drawn
            height: 20
            text: T.clock(seek.pressed ? seek.value : wave.position)
            color: wave.colors.dim
            font.pixelSize: T.cardCredit
        }
        LabelText {
            id: end
            visible: wave.drawn
            anchors.right: parent.right
            height: 20
            text: T.clock(wave.entry.duration)
            color: wave.colors.dim
            font.pixelSize: T.cardCredit
        }
        Row {
            id: facts
            objectName: "trackFacts"
            readonly property bool roomy: width + 2 * end.width + 2 * T.margin < under.width
            x: wave.drawn && roomy ? Math.round((under.width - width) / 2) : 0
            y: wave.drawn && !roomy && wave.told ? 22 : 0
            height: 20
            spacing: 22
            HoverHandler { id: analysed }
            ToolTip.visible: analysed.hovered && !!trackAnalysis.source
            ToolTip.text: qsTr("Analysis from %1").arg(trackAnalysis.source)
            ToolTip.delay: T.tooltipDelay
            Fact {
                objectName: "tempoFact"
                label: qsTr("Tempo")
                value: trackAnalysis.tempo ? qsTr("%1 BPM").arg(trackAnalysis.tempo) : ""
            }
            Fact {
                objectName: "keyFact"
                label: qsTr("Key")
                value: trackAnalysis.keyName
            }
            Fact {
                objectName: "camelotFact"
                label: qsTr("Camelot")
                value: trackAnalysis.camelot
            }
        }
    }
}
