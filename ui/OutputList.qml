import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: outputs
    signal selected()
    spacing: T.gap
    ActionButton {
        visible: n.canLocal && !n.demo
        enabled: sourceSession.connected && !sourceSession.local
        Layout.fillWidth: true
        alignLeft: true
        glyph: "monitor"
        text: player.state.waiting ? qsTr("Connecting to this computer…")
            : player.state.local ? qsTr("This computer · connected")
            : sourceSession.local ? qsTr("This computer · unavailable") : qsTr("Listen on this computer")
        active: player.state.local
        opacity: 1
        onClicked: {
            player.useLocal();
            outputs.selected();
        }
    }
    ListView {
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        model: player.devices
        delegate: ActionButton {
            required property var modelData
            width: ListView.view.width
            alignLeft: true
            glyph: "speaker"
            active: player.state.id === modelData.id
            text: modelData.name || ""
            onClicked: {
                player.choose(modelData.id);
                outputs.selected();
            }
        }
        LabelText {
            visible: parent.count === 0 && !sourceSession.local
            width: parent.width
            text: qsTr("No outputs available")
            color: T.dim
        }
    }
}
