import Sillage 1.0
import QtQuick
import QtQuick.Layouts

// Tempo and key of a track, as the source analyzed them.
ColumnLayout {
    id: facts
    objectName: "musicalFacts"
    spacing: 2
    property Analysis engine: analysis
    // Pages that show the values elsewhere keep only the note.
    property bool showSummary: true
    readonly property bool ready: engine.status === Analysis.Ready
    readonly property string summary: {
        const parts = [];
        if (facts.engine.tempo)
            parts.push(qsTr("%1 BPM").arg(facts.engine.tempo));
        if (facts.engine.keyName)
            parts.push(facts.engine.keyName);
        if (facts.engine.camelot)
            parts.push(facts.engine.camelot);
        return parts.join(" · ");
    }
    readonly property string note: {
        switch (facts.engine.status) {
        case Analysis.Ready:
            return qsTr("Analysis from %1").arg(facts.engine.source);
        case Analysis.Unavailable:
            return qsTr("No tempo or key from the source for this track.");
        case Analysis.Failed:
            return qsTr("Tempo and key could not be loaded.");
        default:
            return "";
        }
    }
    visible: showSummary && !!summary || !!note
    Accessible.role: Accessible.StaticText
    Accessible.name: ready ? [facts.engine.tempo ? qsTr("Tempo %1 beats per minute").arg(facts.engine.tempo) : "",
                              facts.engine.keyName ? qsTr("Key %1").arg(facts.engine.keyName) : "",
                              facts.engine.camelot ? qsTr("Camelot %1").arg(facts.engine.camelot) : ""]
                             .filter(Boolean).join(", ") : note
    LabelText {
        objectName: "musicalSummary"
        visible: facts.showSummary && facts.ready && !!facts.summary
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
