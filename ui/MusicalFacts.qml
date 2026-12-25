import Sillage 1.0
import QtQuick
import QtQuick.Controls

// Tempo and key of the current song on one quiet line, as the source analysed them. Without an
// analysis there is nothing to say here.
LabelText {
    id: facts
    objectName: "musicalFacts"
    property Analysis engine: analysis
    readonly property string summary: engine.status !== Analysis.Ready ? ""
        : [engine.tempo ? qsTr("%1 BPM").arg(engine.tempo) : "", engine.keyName, engine.camelot]
            .filter(Boolean).join(" · ")
    height: 19
    text: summary
    textFormat: Text.PlainText
    color: T.dim
    font.pixelSize: T.small
    Accessible.role: Accessible.StaticText
    Accessible.name: [engine.tempo ? qsTr("Tempo %1 beats per minute").arg(engine.tempo) : "",
                      engine.keyName ? qsTr("Key %1").arg(engine.keyName) : "",
                      engine.camelot ? qsTr("Camelot %1").arg(engine.camelot) : ""].filter(Boolean).join(", ")
    HoverHandler { id: hover }
    ToolTip.visible: hover.hovered && !!engine.source
    ToolTip.text: qsTr("Analysis from %1").arg(engine.source)
    ToolTip.delay: T.tooltipDelay
}
