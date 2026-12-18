import Sillage 1.0
import QtQuick
import QtQuick.Layouts

// People behind the song, grouped by what they did. MusicBrainz provides them in every source.
SectionCard {
    id: section
    // The source's artists of this song, to link and illustrate the people it also knows.
    property var artists: []
    // The user owns a file of this song and can complete its tags.
    property bool taggable: false
    readonly property var groups: [
        ["performing", qsTr("Performing artists")],
        ["writing", qsTr("Composition & lyrics")],
        ["production", qsTr("Production & engineering")]
    ]
    title: qsTr("Credits")
    visible: songCredits.status !== Credits.Idle

    function artistNamed(name) {
        return artists.find(artist => artist.title.toLowerCase() === name.toLowerCase()) || null;
    }

    Repeater {
        model: section.groups
        ColumnLayout {
            id: group
            required property var modelData
            readonly property var people: songCredits.people.filter(person => person.group === modelData[0])
            visible: people.length > 0
            Layout.fillWidth: true
            spacing: T.gap
            LabelText {
                text: group.modelData[1]
                color: T.dim
                font.pixelSize: T.small
            }
            GridLayout {
                Layout.fillWidth: true
                Layout.leftMargin: T.gap
                columns: Math.max(1, Math.floor(section.width / 320))
                columnSpacing: T.pad
                rowSpacing: T.pad
                uniformCellWidths: true
                Repeater {
                    model: group.people
                    PersonRow {
                        required property var modelData
                        objectName: "songCredit"
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignTop
                        name: modelData.name
                        roles: modelData.roles
                        reference: section.artistNamed(name)
                        art: reference?.art || ""
                    }
                }
            }
        }
    }
    LabelText {
        objectName: "creditsNote"
        visible: !!text
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        color: T.dim
        font.pixelSize: T.small
        text: {
            switch (songCredits.status) {
            case Credits.Loading:
                return qsTr("Looking for credits on MusicBrainz…");
            case Credits.Unavailable:
                if (songCredits.link)
                    return qsTr("MusicBrainz has no credits for this song yet.");
                return section.taggable
                    ? qsTr("MusicBrainz did not recognize this song. Add an ISRC or a MusicBrainz ID to its tags, for example with MusicBrainz Picard.")
                    : qsTr("MusicBrainz did not recognize this song.");
            case Credits.Failed:
                return qsTr("MusicBrainz could not be reached.");
            default:
                return n.demo ? qsTr("Invented demo credits") : "";
            }
        }
    }
    ActionButton {
        visible: songCredits.status === Credits.Failed
        glyph: "refresh-cw"
        text: qsTr("Try again")
        onClicked: songCredits.retry()
    }
    MediaLink {
        objectName: "creditsLink"
        visible: !!songCredits.link
        text: songCredits.status === Credits.Ready ? qsTr("Credits from MusicBrainz")
            : qsTr("Add credits on MusicBrainz")
        onClicked: Qt.openUrlExternally(songCredits.link)
    }
}
