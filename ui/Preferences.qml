import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Flickable {
    objectName: "preferencesPage"
    clip: true
    contentHeight: form.height + T.pageBottom + T.margin + form.y
    ScrollBar.vertical: ThemeScrollBar {}
    ColumnLayout {
        id: form
        x: T.margin
        y: T.pageTop
        width: Math.min(parent.width - x * 2, 720)
        spacing: T.pad
        LabelText {
            text: sourceSession.connected || n.demo ? qsTr("Settings") : qsTr("Welcome to Sillage")
            font.pixelSize: T.title
            font.bold: true
            Layout.fillWidth: true
        }
        LabelText {
            visible: n.demo
            text: qsTr("Demo without audio. Restart Sillage without --demo to connect.")
            color: T.accent
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        Loader {
            Layout.fillWidth: true
            source: systemApp.settingsPage
            visible: status === Loader.Ready
        }
        ActionButton {
            visible: n.canOutput
            glyph: "speaker"
            text: player.state.device || qsTr("Choose an output")
            onClicked: n.showPanel(true)
        }
        LabelText {
            text: qsTr("Layout")
            font.pixelSize: T.heading
            font.bold: true
        }
        component Choice: SettingChoice {
            Layout.fillWidth: true
            value: T.theme[key]
            onPicked: next => systemApp.setPreference(key, next)
        }
        Choice {
            label: qsTr("Player style")
            key: "playerStyle"
            options: [["floating", qsTr("Floating")], ["fixed", qsTr("Fixed")]]
        }
        Choice {
            label: qsTr("Progress bar")
            key: "progressStyle"
            options: [["bar", qsTr("Standard")], ["waveform", qsTr("Waveform")]]
        }
        LabelText {
            visible: T.theme.progressStyle === "waveform"
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: T.dim
            font.pixelSize: T.small
            text: qsTr("The waveform shows the loudness envelope that the source has already "
                + "analyzed. Other tracks keep the standard bar.")
        }
        Choice {
            label: qsTr("Player position")
            key: "playerPosition"
            options: [["top", qsTr("Top")], ["bottom", qsTr("Bottom")]]
        }
        Choice {
            label: qsTr("Navigation")
            key: "sidebarPosition"
            options: [["left", qsTr("Left")], ["right", qsTr("Right")]]
        }
        Choice {
            label: qsTr("Interface density")
            key: "density"
            options: [["standard", qsTr("Standard")], ["compact", qsTr("Compact")]]
        }
        LabelText {
            text: qsTr("Appearance")
            font.pixelSize: T.heading
            font.bold: true
        }
        Choice {
            label: qsTr("Theme")
            key: "mode"
            options: [["dark", qsTr("Dark")], ["light", qsTr("Light")], ["custom", qsTr("Custom")]]
        }
        Flow {
            Layout.fillWidth: true
            spacing: T.gap
            Repeater {
                model: T.swatches
                Button {
                    required property string modelData
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    width: T.row
                    height: width
                    Accessible.name: qsTr("Accent %1").arg(modelData)
                    background: Rectangle {
                        radius: width / 2
                        color: modelData
                        border.color: parent.visualFocus ? T.focusRing : T.text
                        border.width: parent.visualFocus || T.accent == modelData ? 3 : 0
                    }
                    onClicked: systemApp.setPreference("accent", modelData)
                }
            }
            ActionButton {
                text: qsTr("Theme accent")
                onClicked: systemApp.setPreference("accent", "")
            }
        }
        component Input: Flow {
            id: input
            required property string label
            required property string key
            Layout.fillWidth: true
            spacing: T.gap
            LabelText {
                text: input.label
                width: Math.min(input.width, 168)
                height: Math.max(T.row, implicitHeight)
                wrapMode: Text.Wrap
            }
            Field {
                id: entry
                objectName: "input-" + input.key
                width: Math.min(input.width, 210)
                placeholderText: String(T.theme[input.key])
                Accessible.name: input.label
                maximumLength: 80
                onAccepted: apply.clicked()
            }
            ActionButton {
                id: apply
                objectName: "apply-" + input.key
                text: entry.text.trim() ? qsTr("Apply") : qsTr("Use theme")
                onClicked: {
                    systemApp.setPreference(input.key, entry.text.trim());
                    entry.clear();
                }
            }
        }
        Input { label: qsTr("Font family"); key: "font" }
        Input { label: qsTr("Background"); key: "background" }
        Input { label: qsTr("Player surface"); key: "surface" }
        Input { label: qsTr("Text color"); key: "text" }
        Input { label: qsTr("Accent color"); key: "accent" }
        Choice {
            label: qsTr("Artwork backdrop")
            key: "showBackdrop"
            options: [[true, qsTr("On")], [false, qsTr("Off")]]
        }
        Choice {
            label: qsTr("Blur")
            key: "blur"
            options: [[true, qsTr("On")], [false, qsTr("Off")]]
        }
        Choice {
            label: qsTr("Animations")
            key: "motion"
            options: [["off", qsTr("Off")], ["reduced", qsTr("Reduced")], ["full", qsTr("Full")]]
        }
        Choice {
            visible: T.theme.motion !== "off"
            label: qsTr("Animation speed")
            key: "speed"
            options: [["fast", qsTr("Fast")], ["normal", qsTr("Normal")], ["slow", qsTr("Slow")]]
        }
        Flow {
            Layout.fillWidth: true
            spacing: T.gap
            ActionButton {
                text: qsTr("Reload theme")
                glyph: "refresh-cw"
                onClicked: systemApp.reload()
            }
            ActionButton {
                text: qsTr("Use file defaults")
                onClicked: systemApp.resetAppearance(true)
            }
            ActionButton {
                objectName: "resetAppearance"
                text: qsTr("Restore defaults")
                onClicked: {
                    T.showSidebar = true;
                    systemApp.resetAppearance(false);
                }
            }
        }
        LabelText {
            objectName: "themeDiagnostics"
            Layout.fillWidth: true
            visible: T.theme.mode === "custom" || systemApp.themeDiagnostics.length > 0
            text: systemApp.themePath + "\n" + systemApp.themeDiagnostics.join("\n")
            textFormat: Text.PlainText
            wrapMode: Text.WrapAnywhere
        }
        LabelText {
            text: qsTr("Integrations")
            font.pixelSize: T.heading
            font.bold: true
        }
        LabelText {
            text: "MusicBrainz"
            font.bold: true
        }
        LabelText {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: T.dim
            text: qsTr("Opening a song page asks MusicBrainz, an open music database, who made the song. It receives the recording identifiers, or the title, artist and duration. No account is needed.")
        }
        SettingChoice {
            Layout.fillWidth: true
            label: qsTr("Song credits")
            key: "credits"
            value: songCredits.enabled
            options: [[true, qsTr("On")], [false, qsTr("Off")]]
            onPicked: next => songCredits.enabled = next
        }
        DiscordSettings {
            Layout.fillWidth: true
        }
    }
}
