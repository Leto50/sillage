import QtQuick

// Drops the upcoming entries. The first press asks, the second one clears. The icon keeps its place
// at the right end, and the question comes beside it.
ActionButton {
    id: clear
    property bool offered: true
    property bool asking: false
    LayoutMirroring.enabled: true
    leftPadding: (T.row - size) / 2
    rightPadding: leftPadding
    implicitWidth: asking ? implicitContentWidth + T.row - size : T.row
    glyph: "list-x"
    text: asking ? qsTr("Clear the queue?") : ""
    hint: asking ? "" : qsTr("Clear queue")
    tint: asking ? T.danger : T.text
    onOfferedChanged: asking = false
    onVisibleChanged: asking = false
    onClicked: {
        if (asking)
            n.clearUpcoming();
        asking = !asking;
    }
    // Takes the second press of a double click, which comes before anyone can read the question.
    onDoubleClicked: {}
    Timer {
        running: clear.asking
        interval: 4000
        onTriggered: clear.asking = false
    }
}
