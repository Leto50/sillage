import QtQuick

// What Sillage asks other services, and what it tells them.
SettingsTab {
    SettingRow {
        name: qsTr("Song credits")
        note: qsTr("Opening the page of a song asks MusicBrainz, an open music database, who made it. No account is needed.")
        SettingLine {
            text: qsTr("Show the credits")
            note: qsTr("MusicBrainz receives the identifiers of the recording, or its title, artist and duration.")
            Toggle {
                objectName: "toggle-credits"
                label: qsTr("Show the credits")
                on: songCredits.enabled
                onClicked: songCredits.enabled = !on
            }
        }
    }
    SettingRow {
        name: "Discord"
        note: qsTr("Shows what you listen to in the Discord app of this computer. Your Discord settings decide who sees it.")
        DiscordSettings {
            width: parent.width
        }
    }
}
