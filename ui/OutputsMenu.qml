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

    // Beside `pane`, which holds the button, with their right ends aligned. Without a pane, the list
    // starts where the button does.
    function openFor(source, pane = null) {
        const host = pane ?? source;
        const place = host.mapToItem(windowContent, Qt.rect(0, 0, host.width, host.height));
        const over = place.top - T.gap - margins;
        const under = windowContent.height - margins - place.bottom - T.gap;
        button = source;
        above = fullHeight() > under && over > under;
        edge = above ? place.top - T.gap : place.bottom + T.gap;
        room = above ? over : under;
        x = pane ? place.right - width : place.left;
        openedBy(source);
        open();
    }
    function choose(id) {
        if (n.demo)
            sample = id;
        else if (id)
            player.choose(id);
        else if (!sourceSession.local)
            player.useLocal();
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
        text: qsTr("Listen on")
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
        text: qsTr("No outputs available")
    }
    MenuLine {}
    Output {
        objectName: "outputSettings"
        glyph: "settings-2"
        text: "Réglages audio"
        onTriggered: setup.show("source")
    }
}
