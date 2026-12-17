import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: page
    spacing: T.pad
    readonly property var values: discord.settings
    readonly property var shown: discord.preview
    readonly property var statusTexts: ({
            disabled: qsTr("Disabled. Nothing is sent to Discord."),
            inactive: qsTr("Inactive in demo mode."),
            unconfigured: qsTr("This build has no Discord application ID."),
            unavailable: qsTr("Discord is not reachable. Sillage keeps trying."),
            connecting: qsTr("Connecting to Discord…"),
            connected: qsTr("Connected to Discord."),
            error: qsTr("Discord refused the request.")
        })
    readonly property var presets: [
        [qsTr("Title, then artist"), "{title}", "{artist}"],
        [qsTr("Artist and title, then album"), "{artist} - {title}", "{album}"],
        [qsTr("Title, then artist and album"), "{title}", "{artist} · {album}"]
    ]

    component Choice: SettingChoice {
        Layout.fillWidth: true
        value: page.values[key]
        onPicked: next => discord.set(key, next)
    }
    component Toggle: Choice {
        options: [[true, qsTr("On")], [false, qsTr("Off")]]
    }
    component Note: LabelText {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
    }
    component Template: Flow {
        id: template
        required property string label
        required property string key
        property bool refused: false
        readonly property string saved: page.values[key]
        // Also restores the field after a preset or a reset, which typing alone would not follow.
        function restore() {
            refused = false;
            entry.text = saved;
        }
        onSavedChanged: restore()
        Connections {
            target: discord
            function onSettingsChanged() { template.restore(); }
        }
        Layout.fillWidth: true
        spacing: T.gap
        LabelText {
            text: template.label
            width: Math.min(template.width, 168)
            height: Math.max(T.row, implicitHeight)
            wrapMode: Text.Wrap
        }
        Field {
            id: entry
            objectName: "discord-input-" + template.key
            width: Math.min(template.width, 260)
            text: template.saved
            maximumLength: 128
            Accessible.name: template.label
            onTextEdited: template.refused = false
            onAccepted: apply.clicked()
        }
        ActionButton {
            id: apply
            objectName: "discord-apply-" + template.key
            text: qsTr("Apply")
            onClicked: template.refused = !discord.set(template.key, entry.text)
        }
        LabelText {
            visible: template.refused
            width: template.width
            wrapMode: Text.Wrap
            color: T.accent
            text: qsTr("Use only the {title}, {artist} and {album} placeholders.")
        }
    }

    LabelText {
        text: "Discord"
        font.bold: true
    }
    Note {
        color: T.dim
        text: qsTr("Rich Presence shares what you listen to with the Discord app on this computer. Your Discord settings decide who can see it.")
    }
    Toggle {
        label: qsTr("Rich Presence")
        key: "enabled"
    }
    Note {
        objectName: "discordStatus"
        text: page.statusTexts[discord.status] + (discord.status === "error" && discord.diagnostic ? "\n" + discord.diagnostic : "")
    }
    Toggle { label: qsTr("Track title"); key: "title" }
    Toggle { label: qsTr("Artist"); key: "artist" }
    Toggle { label: qsTr("Album"); key: "album" }
    Toggle { label: qsTr("Playback time"); key: "progress" }
    Choice {
        label: qsTr("Artwork")
        key: "artwork"
        options: [["track", qsTr("Track cover")], ["icon", qsTr("Sillage icon")], ["none", qsTr("None")]]
    }
    Choice {
        label: qsTr("While paused")
        key: "paused"
        options: [["hide", qsTr("Hide")], ["show", qsTr("Show as paused")]]
    }
    Toggle { label: qsTr("Public track link"); key: "link" }
    Flow {
        Layout.fillWidth: true
        spacing: T.gap
        LabelText {
            text: qsTr("Text presets")
            width: Math.min(parent.width, 168)
            height: Math.max(T.row, implicitHeight)
            wrapMode: Text.Wrap
        }
        Repeater {
            model: page.presets
            ActionButton {
                required property var modelData
                required property int index
                objectName: "discord-preset-" + index
                text: modelData[0]
                active: page.values.details === modelData[1] && page.values.state === modelData[2]
                glyph: active ? "check" : ""
                onClicked: {
                    discord.set("details", modelData[1]);
                    discord.set("state", modelData[2]);
                }
            }
        }
    }
    Template { label: qsTr("First line"); key: "details" }
    Template { label: qsTr("Second line"); key: "state" }

    Rectangle {
        objectName: "discordPreview"
        Layout.fillWidth: true
        implicitHeight: preview.implicitHeight + T.pad * 2
        color: T.shade
        radius: T.radius
        border.color: T.line
        border.width: T.border
        RowLayout {
            id: preview
            x: T.pad
            y: T.pad
            width: parent.width - T.pad * 2
            spacing: T.pad
            Image {
                visible: !page.shown.hidden && page.shown.image !== "none"
                Layout.preferredWidth: T.dock
                Layout.preferredHeight: T.dock
                Layout.alignment: Qt.AlignTop
                sourceSize: Qt.size(T.dock, T.dock)
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                source: page.shown.image === "track" && page.shown.art ? page.shown.art : "../assets/icon.svg"
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: T.gap / 2
                Note {
                    color: T.dim
                    text: page.shown.sample ? qsTr("Preview with sample data") : qsTr("Preview")
                }
                Note {
                    objectName: "discordPreviewHidden"
                    visible: page.shown.hidden
                    text: qsTr("Nothing is shown while paused.")
                }
                Note {
                    visible: !page.shown.hidden
                    text: qsTr("Listening to Sillage")
                    font.bold: true
                }
                Note { objectName: "discordPreviewDetails"; visible: text !== ""; text: page.shown.details }
                Note { objectName: "discordPreviewState"; visible: text !== ""; text: page.shown.state }
                Note { visible: text !== ""; text: page.shown.album; color: T.dim }
                Note { visible: page.shown.progress; text: qsTr("With playback time"); color: T.dim }
                Note { visible: page.shown.button; text: qsTr("Button: Open track"); color: T.dim }
            }
        }
    }
    Note {
        color: T.dim
        text: qsTr("Discord draws the final activity. The track cover and link are sent only when a public address is known, otherwise the Sillage icon is used.")
    }
    ActionButton {
        objectName: "discordReset"
        text: qsTr("Reset presence options")
        onClicked: discord.reset()
    }
}
