import QtQuick

// Where the player and navigation stand, and how much room everything takes.
SettingsTab {
    id: page
    SettingRow {
        name: qsTr("Player")
        note: qsTr("Its shape and its place.")
        PictureChoices {
            label: qsTr("Player")
            prefix: "player-"
            current: T.theme.playerStyle + "-" + T.theme.playerPosition
            options: [
                {value: "floating-bottom", text: qsTr("Floating, bottom"), look: {}},
                {value: "floating-top", text: qsTr("Floating, top"), look: {top: true}},
                {value: "fixed-bottom", text: qsTr("Fixed, bottom"), look: {fixed: true}},
                {value: "fixed-top", text: qsTr("Fixed, top"), look: {fixed: true, top: true}}
            ]
            onChosen: value => {
                const [style, position] = value.split("-");
                systemApp.setPreference("playerStyle", style);
                systemApp.setPreference("playerPosition", position);
            }
        }
    }
    SettingRow {
        name: qsTr("Navigation")
        note: qsTr("The side of the column.")
        PictureChoices {
            label: qsTr("Navigation")
            prefix: "sidebarPosition-"
            current: T.theme.sidebarPosition
            options: [
                {value: "left", text: qsTr("On the left"), look: {}},
                {value: "right", text: qsTr("On the right"), look: {right: true}}
            ]
            onChosen: value => systemApp.setPreference("sidebarPosition", value)
        }
    }
    SettingRow {
        name: qsTr("Density")
        note: qsTr("The space between items.")
        PictureChoices {
            label: qsTr("Density")
            prefix: "density-"
            current: T.theme.density
            options: [
                {value: "standard", text: qsTr("Standard"), look: {}},
                {value: "compact", text: qsTr("Compact"), look: {dense: true}}
            ]
            onChosen: value => systemApp.setPreference("density", value)
        }
    }
    SettingRow {
        name: qsTr("Progress")
        note: qsTr("The waveform comes from the source. Without one, the bar stays.")
        PictureChoices {
            label: qsTr("Progress")
            prefix: "progressStyle-"
            columns: 2
            current: T.theme.progressStyle
            options: [
                {value: "bar", text: qsTr("Bar"), look: false},
                {value: "waveform", text: qsTr("Waveform"), look: true}
            ]
            drawing: Component { Strand {} }
            onChosen: value => systemApp.setPreference("progressStyle", value)
        }
    }

    // The progress of a song, a third of the way through.
    component Strand: Rectangle {
        id: strand
        readonly property QtObject colors: page.colors
        // Whether it shows the loudness of the song.
        property var look: false
        readonly property real played: 0.36
        readonly property bool pale: T.pageLuminance > 0
        height: 58
        radius: 12
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: Qt.rgba(1, 1, 1, strand.pale ? 0.55 : 0.12) }
            GradientStop { position: 0.3; color: Qt.rgba(1, 1, 1, strand.pale ? 0.55 : 0.04) }
        }
        Item {
            anchors.fill: parent
            anchors.leftMargin: 18
            anchors.rightMargin: 18
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                visible: !strand.look
                width: parent.width
                height: T.sliderWidth
                radius: height / 2
                color: strand.colors.groove
                Rectangle {
                    width: parent.width * strand.played
                    height: parent.height
                    radius: parent.radius
                    color: strand.colors.text
                    Rectangle {
                        anchors.right: parent.right
                        anchors.rightMargin: -width / 2
                        anchors.verticalCenter: parent.verticalCenter
                        width: T.small
                        height: width
                        radius: width / 2
                        color: strand.colors.text
                    }
                }
            }
            WaveformBars {
                id: wave
                anchors.verticalCenter: parent.verticalCenter
                visible: !!strand.look
                width: parent.width
                height: 32
                step: 5
                gap: 2
                rounded: true
                progress: strand.played
                base: Qt.alpha(strand.colors.text, 0.36)
                fill: strand.colors.text
                // Three swells with a beat on top, fading in and out.
                values: visible ? Array.from({length: slots}, (bar, index) => {
                    const place = index / slots;
                    const swell = 0.55 + 0.35 * Math.sin(place * Math.PI * 4);
                    const beat = 0.5 + 0.5 * Math.abs(Math.sin(place * 540 + 1));
                    return swell * beat * Math.min(1, place * 12, (1 - place) * 10);
                }) : []
            }
        }
    }
}
