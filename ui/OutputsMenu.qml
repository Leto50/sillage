import QtQuick
import QtQuick.Controls
import "Demo.js" as Demo

// Where the music plays. The list opens beside the button that asks for it.
GlassMenu {
    id: outputsList
    objectName: "outputsMenu"
    property Item button: null
    property bool above: false
    // The top of the list, or its bottom when it opens above, and how far it may go from there.
    property real edge: 0
    property real room: 0
    // The demo has no player, so it only remembers the choice.
    property string sample: ""
    readonly property string current: n.demo ? sample : player.state.id
    readonly property bool usable: n.canOutput
    // What waits for an output, if any. Closing the list without a choice gives it up.
    property var start: null

    // Beside `pane`, which holds the button, with their right ends aligned.
    function openFor(source, pane, waiting = null) {
        const place = pane.mapToItem(windowContent, Qt.rect(0, 0, pane.width, pane.height));
        const over = place.top - T.gap - margins;
        const under = windowContent.height - margins - place.bottom - T.gap;
        button = source;
        start = waiting;
        above = fullHeight() > under && over > under;
        edge = above ? place.top - T.gap : place.bottom + T.gap;
        room = above ? over : under;
        x = place.right - width;
        openedBy(source);
        open();
    }
    function choose(id) {
        if (n.demo)
            sample = id;
        else if (id)
            player.choose(id);
        else if (!player.state.local)
            player.useLocal();
        // The closing list still takes clicks.
        const waiting = start;
        start = null;
        waiting?.();
    }

    implicitWidth: 290
    height: Math.min(implicitHeight, room)
    y: above ? edge - height : edge
    onUsableChanged: if (!usable)
        close()

    LabelText {
        height: implicitHeight
        leftPadding: 11
        topPadding: 8
        bottomPadding: 7
        text: qsTr("Audio output")
        color: T.dim
        font.pixelSize: 13
        font.weight: T.semibold
    }
    component Output: MenuChoice {
        implicitHeight: 42
    }
    Output {
        id: local
        objectName: "localOutput"
        offered: n.canLocal
        glyph: "monitor"
        text: qsTr("This computer")
        on: n.demo ? !outputsList.sample : player.state.local
        note: n.demo ? "" : player.state.waiting ? qsTr("Connecting…")
            : sourceSession.local && !on ? qsTr("Unavailable") : ""
        onTriggered: outputsList.choose("")
    }
    Instantiator {
        id: devices
        model: n.demo ? Demo.outputs : player.devices
        delegate: Output {
            required property var modelData
            objectName: "output"
            glyph: "speaker"
            text: modelData.name || ""
            on: outputsList.current === modelData.id
            onTriggered: outputsList.choose(modelData.id)
        }
        // After the title and this computer.
        onObjectAdded: (index, object) => outputsList.insertItem(2 + index, object)
        onObjectRemoved: (index, object) => outputsList.removeItem(object)
    }
    Output {
        objectName: "noOutput"
        offered: !devices.count && !local.offered
        ready: false
        glyph: "speaker"
        text: qsTr("No audio output available")
    }
    MenuLine { offered: settings.offered }
    Output {
        id: settings
        objectName: "outputSettings"
        // The demo has no audio to set up.
        offered: !n.demo
        glyph: "settings-2"
        text: "Réglages audio"
        onTriggered: setup.show("source")
    }
}
