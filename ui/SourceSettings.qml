import QtQuick
import "Demo.js" as Demo

// Where the music comes from and where it plays. The source describes itself in its own rows.
SettingsTab {
    id: page

    SettingRow {
        visible: n.demo || provided.status !== Loader.Ready
        name: n.demo ? qsTr("Demo") : systemApp.sourceName
        SettingLine {
            text: n.demo ? qsTr("Demo without audio") : sourceSession.status
            note: n.demo ? qsTr("Restart Sillage without --demo to connect.") : ""
        }
    }
    Loader {
        id: provided
        objectName: "sourceSettings"
        visible: status === Loader.Ready
        width: parent.width
        source: n.demo ? "" : systemApp.settingsPage
    }
    SettingRow {
        visible: n.canOutput
        name: qsTr("Active output")
        note: qsTr("Where the music plays.")
        PaneButton {
            id: output
            objectName: "activeOutput"
            readonly property string device: n.demo ? Demo.outputs.find(item => item.id === outputsMenu.sample)?.name ?? ""
                : player.state.local ? "" : player.state.device
            readonly property bool here: n.demo ? !outputsMenu.sample : player.state.local
            implicitHeight: 39
            implicitWidth: Math.ceil(implicitContentWidth) + leftPadding + rightPadding
            leftPadding: T.pad
            rightPadding: 14
            text: here ? qsTr("This computer") : device || qsTr("Choose an output")
            onClicked: outputsMenu.openFor(output)
            contentItem: Row {
                spacing: 9
                Glyph {
                    anchors.verticalCenter: parent.verticalCenter
                    glyph: output.here ? "monitor" : "speaker"
                    size: 17
                }
                LabelText {
                    anchors.verticalCenter: parent.verticalCenter
                    text: output.text
                    textFormat: Text.PlainText
                    font.weight: Font.Medium
                }
                Glyph {
                    anchors.verticalCenter: parent.verticalCenter
                    glyph: "chevron-right"
                    size: 15
                }
            }
        }
    }
}
