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
    readonly property int space: told ? 9 : 0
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
    // The outline of the handle reaches a little further.
    clip: height < implicitHeight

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
            // The player tells where the song is. This tells where the pointer would take it.
            Rectangle {
                objectName: "seekTarget"
                visible: seek.pressed
                x: Math.max(0, Math.min(seek.width - width, seek.width * seek.visualPosition - width / 2))
                y: Math.round((seek.height - height) / 2)
                width: target.implicitWidth + 16
                height: 24
                radius: 8
                color: wave.colors.raised
                border.width: T.border
                border.color: wave.colors.hair
                LabelText {
                    id: target
                    anchors.centerIn: parent
                    text: T.clock(seek.value)
                    color: wave.colors.text
                    font.pixelSize: T.cardCredit
                    font.weight: T.semibold
                }
            }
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
        height: wave.told ? facts.height : 0
        Row {
            id: facts
            objectName: "trackFacts"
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
