import QtQuick
import QtQuick.Controls

// Sharing with Discord: whether it is on, what it says, and how that will look.
Column {
    id: page
    property QtObject colors: parent?.colors ?? T
    readonly property var values: discord.settings
    readonly property bool sharing: values.enabled
    readonly property var statusTexts: ({
            disabled: qsTr("Nothing is sent to Discord."),
            inactive: qsTr("Inactive in demo mode."),
            unconfigured: qsTr("This build has no Discord application ID."),
            unavailable: qsTr("Discord is not reachable. Sillage keeps trying."),
            connecting: qsTr("Connecting to Discord…"),
            connected: qsTr("Connected to Discord."),
            error: qsTr("Discord refused the request.")
        })
    readonly property var wordings: [
        {text: qsTr("Title, then artist"), details: "{title}", state: "{artist}"},
        {text: qsTr("Artist and title, then album"), details: "{artist} - {title}", state: "{album}"},
        {text: qsTr("Title, then artist and album"), details: "{title}", state: "{artist} · {album}"}
    ]
    readonly property int wording: wordings.findIndex(preset =>
        preset.details === values.details && preset.state === values.state)
    // The user writes the two lines. Any text that is not one of the wordings shows them, too.
    property bool writing: false
    readonly property bool free: writing || wording < 0

    function say(index) {
        writing = index < 0;
        if (writing)
            return;
        discord.set("details", wordings[index].details);
        discord.set("state", wordings[index].state);
    }

    component Pick: SettingLine {
        id: pick
        required property string key
        property alias choices: segments.choices
        Segments {
            id: segments
            colors: pick.colors
            prefix: "discord-" + pick.key + "-"
            label: pick.text
            note: pick.note
            low: true
            current: page.values[pick.key]
            onChosen: value => discord.set(pick.key, value)
        }
    }
    component Line: SettingLine {
        id: line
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
            function onSettingsChanged() {
                line.restore();
            }
        }
        note: refused ? qsTr("Only {title}, {artist} and {album} can be replaced.") : ""
        Field {
            id: entry
            colors: line.colors
            objectName: "discord-input-" + line.key
            width: Math.min(258, line.width * 0.55)
            height: 36
            rightPadding: apply.visible ? apply.width + 4 : 11
            leftPadding: 11
            font.pixelSize: 13
            text: line.saved
            maximumLength: 128
            Accessible.name: line.text
            Accessible.description: line.note
            onTextEdited: line.refused = false
            onAccepted: apply.clicked()
            ActionButton {
                id: apply
                colors: line.colors
                objectName: "discord-apply-" + line.key
                anchors.right: parent.right
                anchors.rightMargin: 3
                anchors.verticalCenter: parent.verticalCenter
                visible: entry.text !== line.saved
                implicitWidth: 30
                implicitHeight: 30
                glyph: "check"
                size: 15
                tint: colors.mark
                hint: qsTr("Apply")
                onClicked: line.refused = !discord.set(line.key, entry.text)
            }
        }
    }

    SettingLine {
        text: qsTr("Share what plays")
        note: page.statusTexts[discord.status]
            + (discord.status === "error" && discord.diagnostic ? "\n" + discord.diagnostic : "")
        Toggle {
            objectName: "discord-enabled"
            label: qsTr("Share what plays")
            on: page.sharing
            onClicked: discord.set("enabled", !on)
        }
    }
    Flow {
        visible: page.sharing
        width: Math.min(parent.width, 620)
        topPadding: 12
        bottomPadding: 18
        spacing: 8
        Repeater {
            model: [["title", qsTr("Title")], ["artist", qsTr("Artist")], ["album", qsTr("Album")],
                    ["progress", qsTr("Playing time")], ["link", qsTr("Public link")]]
            ActionButton {
                id: chip
                colors: page.colors
                required property var modelData
                readonly property string key: modelData[0]
                objectName: "discord-" + key
                active: page.values[key]
                // For assistive tools.
                checkable: true
                checked: active
                palette.brightText: tint
                implicitHeight: 33
                implicitWidth: Math.ceil(implicitContentWidth) + 28
                spacing: 7
                glyph: active ? "check" : ""
                size: 15
                text: modelData[1]
                tint: active || hovered ? colors.text : colors.dim
                icon.color: colors.mark
                Accessible.role: Accessible.CheckBox
                Accessible.onToggleAction: clicked()
                onClicked: discord.set(key, !active)
                background: Rectangle {
                    radius: height / 2
                    color: chip.active ? chip.colors.lit : "transparent"
                    border.width: chip.visualFocus ? T.focusWidth : T.border
                    border.color: chip.visualFocus ? chip.colors.focusRing : chip.colors.hair
                }
            }
        }
    }
    Pick {
        visible: page.sharing
        key: "artwork"
        text: qsTr("Picture")
        note: page.values.artwork === "track"
            ? qsTr("A cover without a public address is replaced by the Sillage icon.") : ""
        choices: [{value: "track", text: qsTr("Cover")}, {value: "icon", text: qsTr("Icon")}, {value: "none", text: qsTr("None")}]
    }
    Pick {
        visible: page.sharing
        key: "paused"
        text: qsTr("While paused")
        choices: [{value: "hide", text: qsTr("Hide")}, {value: "show", text: qsTr("Show")}]
    }
    SettingLine {
        visible: page.sharing
        text: qsTr("Text")
        PaneButton {
            id: words
            colors: page.colors
            ground: T.well
            objectName: "discordWording"
            implicitHeight: 39
            implicitWidth: Math.ceil(implicitContentWidth) + leftPadding + rightPadding
            leftPadding: T.pad
            rightPadding: 14
            text: page.free ? qsTr("Your own words") : page.wordings[page.wording].text
            onClicked: wordingsMenu.openUnder(words)
            Accessible.name: qsTr("Text") + ", " + text
            contentItem: Row {
                spacing: 7
                LabelText {
                    anchors.verticalCenter: parent.verticalCenter
                    text: words.text
                    color: words.colors.text
                    font.weight: Font.Medium
                }
                Glyph {
                    anchors.verticalCenter: parent.verticalCenter
                    glyph: "chevron-down"
                    color: words.colors.text
                    size: 15
                }
            }
        }
        GlassMenu {
            id: wordingsMenu
            objectName: "discordWordings"
            windowContent: win.contentItem
            width: 258
            function openUnder(source) {
                const place = source.mapToItem(windowContent, Qt.rect(0, 0, source.width, source.height));
                const tall = fullHeight();
                x = place.right - width;
                y = place.bottom + T.gap + tall > windowContent.height - margins ? place.top - T.gap - tall : place.bottom + T.gap;
                openedBy(source);
                open();
            }
            component Wording: MenuChoice {
                required property int index
                objectName: "discord-preset-" + index
                on: index < 0 ? page.free : !page.free && page.wording === index
                onTriggered: page.say(index)
            }
            Wording { index: 0; text: page.wordings[0].text }
            Wording { index: 1; text: page.wordings[1].text }
            Wording { index: 2; text: page.wordings[2].text }
            Wording { index: -1; text: qsTr("Your own words") }
        }
    }
    Line {
        visible: page.sharing && page.free
        key: "details"
        text: qsTr("First line")
    }
    Line {
        visible: page.sharing && page.free
        key: "state"
        text: qsTr("Second line")
    }
    Item {
        visible: page.sharing
        width: 1
        height: 14
    }
    DiscordPreview {
        visible: page.sharing
        width: Math.min(parent.width, 400)
    }
    Item {
        visible: page.sharing
        width: 1
        height: 20
    }
    TextAction {
        colors: page.colors
        objectName: "discordReset"
        visible: page.sharing
        glyph: "refresh-cw"
        text: qsTr("Reset the Discord options")
        onClicked: {
            page.writing = false;
            discord.reset();
        }
    }
}
