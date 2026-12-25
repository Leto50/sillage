import QtQuick

// Where the music comes from. The source describes itself in its own rows.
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
        readonly property QtObject colors: page.colors
        visible: status === Loader.Ready
        width: parent.width
        source: n.demo ? "" : systemApp.settingsPage
    }
}
