import Sillage 1.0
import QtQuick
import QtQuick.Layouts

// Tempo and key of the current track, as the source analyzed them.
ColumnLayout {
    id: facts
    objectName: "musicalFacts"
    spacing: 2
    readonly property bool ready: analysis.status === Analysis.Ready
    readonly property string summary: {
        const parts = [];
        if (analysis.tempo)
            parts.push(qsTr("%1 BPM").arg(analysis.tempo));
        if (analysis.keyName)
            parts.push(analysis.keyName);
        if (analysis.camelot)
            parts.push(analysis.camelot);
        return parts.join(" · ");
    }
    readonly property string note: {
        switch (analysis.status) {
        case Analysis.Ready:
            return qsTr("Analysis from %1").arg(analysis.source);
        case Analysis.Unavailable:
            return qsTr("No tempo or key from the source for this track.");
        case Analysis.Failed:
            return qsTr("Tempo and key could not be loaded.");
        default:
            return "";
        }
    }
    visible: !!summary || !!note
    Accessible.role: Accessible.StaticText
    Accessible.name: ready ? [analysis.tempo ? qsTr("Tempo %1 beats per minute").arg(analysis.tempo) : "",
                              analysis.keyName ? qsTr("Key %1").arg(analysis.keyName) : "",
                              analysis.camelot ? qsTr("Camelot %1").arg(analysis.camelot) : ""]
                             .filter(Boolean).join(", ") : note
    LabelText {
        objectName: "musicalSummary"
        visible: facts.ready && !!facts.summary
        Layout.fillWidth: true
        text: facts.summary
        elide: Text.ElideRight
        font.pixelSize: T.small
        font.weight: Font.DemiBold
    }
    LabelText {
        objectName: "musicalNote"
        visible: !!facts.note
        Layout.fillWidth: true
        text: facts.note
        wrapMode: Text.Wrap
        color: T.dim
        font.pixelSize: T.small
    }
}
