import Sillage 1.0
import QtQuick

// Who made the song: what they did, then their names. MusicBrainz provides it in every source.
Item {
    id: section
    property QtObject colors: T
    // The source's artists of this song, to link the people it also knows.
    property var artists: []
    // The user owns a file of this song and can complete its tags.
    property bool taggable: false
    property bool slim: false
    // Both columns need room for whole names beside the roles.
    readonly property int columns: width < 440 ? 1 : 2
    readonly property int gap: slim ? 26 : 44
    readonly property real side: (width - (columns - 1) * gap) / columns
    // One row for each role, with everyone who had it. The engine sorts the people by kind of work.
    readonly property var rows: {
        const found = [];
        for (const person of songCredits.people) {
            for (const role of person.roles) {
                const row = found.find(known => known.role === role);
                if (row)
                    row.names.push(person.name);
                else
                    found.push({role, names: [person.name]});
            }
        }
        return found;
    }
    // How many rows the first column takes, so that both end at about the same height.
    readonly property int split: {
        const weights = rows.map(row => 1 + Math.floor(row.names.join(", ").length / 26));
        const half = weights.reduce((sum, weight) => sum + weight, 0) / 2;
        let sum = 0, row = 0;
        while (row < weights.length && sum + weights[row] / 2 <= half)
            sum += weights[row++];
        return columns > 1 ? Math.max(1, row) : rows.length;
    }
    visible: songCredits.status !== Credits.Idle
    implicitHeight: list.visible ? list.y + list.height : note.y + note.height

    function artistNamed(name) {
        return artists.find(artist => artist.title.toLowerCase() === name.toLowerCase()) || null;
    }

    ShelfHead {
        id: head
        width: parent.width
        colors: section.colors
        text: qsTr("Credits")
        caption: n.demo ? qsTr("Invented demo credits") : "MusicBrainz"
        reference: songCredits.link
    }
    Row {
        id: list
        visible: section.rows.length > 0
        // The first line starts as close to the title as the text of the other sections.
        y: head.height - 5
        spacing: section.gap
        Repeater {
            model: section.columns
            Column {
                id: half
                required property int index
                width: section.side
                Repeater {
                    model: half.index ? section.rows.slice(section.split) : section.rows.slice(0, section.split)
                    Item {
                        id: credit
                        objectName: "songCredit"
                        required property var modelData
                        readonly property int lead: section.slim ? 108 : 128
                        readonly property int step: section.slim ? 10 : 14
                        width: half.width
                        height: Math.max(role.height, names.height) + 10
                        Accessible.role: Accessible.StaticText
                        Accessible.name: modelData.role + ": " + modelData.names.join(", ")
                        LabelText {
                            id: role
                            objectName: "creditRole"
                            y: 5
                            width: credit.lead
                            text: credit.modelData.role
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            lineHeightMode: Text.FixedHeight
                            lineHeight: 20
                            color: section.colors.dim
                            font.pixelSize: T.cardCredit
                        }
                        Flow {
                            id: names
                            x: credit.lead + credit.step
                            y: 5
                            width: parent.width - x
                            spacing: 5
                            Repeater {
                                model: credit.modelData.names
                                Loader {
                                    id: name
                                    required property string modelData
                                    required property int index
                                    readonly property string text: modelData
                                        + (index + 1 < credit.modelData.names.length ? "," : "")
                                    readonly property var artist: section.artistNamed(modelData)
                                    sourceComponent: artist?.key && n.canBrowse ? link : plain
                                    Component {
                                        id: link
                                        MediaLink {
                                            objectName: "personLink"
                                            width: Math.min(implicitWidth, names.width)
                                            height: Math.max(20, implicitHeight)
                                            lines: 2
                                            colors: section.colors
                                            tint: section.colors.text
                                            text: name.text
                                            label: name.modelData
                                            font.pixelSize: T.body
                                            font.weight: T.semibold
                                            onClicked: n.open(name.artist)
                                        }
                                    }
                                    Component {
                                        id: plain
                                        LabelText {
                                            objectName: "personName"
                                            width: Math.min(implicitWidth, names.width)
                                            wrapMode: Text.Wrap
                                            maximumLineCount: 2
                                            lineHeightMode: Text.FixedHeight
                                            lineHeight: 20
                                            text: name.text
                                            textFormat: Text.PlainText
                                            color: section.colors.text
                                            font.weight: T.semibold
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    Column {
        id: note
        visible: !list.visible
        y: head.height
        width: parent.width
        spacing: T.gap
        LabelText {
            objectName: "creditsNote"
            width: Math.min(parent.width, 560)
            wrapMode: Text.Wrap
            color: section.colors.dim
            font.pixelSize: T.cardCredit
            text: {
                switch (songCredits.status) {
                case Credits.Loading:
                    return qsTr("Looking for credits on MusicBrainz…");
                case Credits.Failed:
                    return qsTr("MusicBrainz could not be reached.");
                default:
                    return songCredits.link ? qsTr("MusicBrainz has no credits for this song yet.")
                        : section.taggable
                        ? qsTr("MusicBrainz did not recognize this song. Add an ISRC or a MusicBrainz ID to its tags, for example with MusicBrainz Picard.")
                        : qsTr("MusicBrainz did not recognize this song.");
                }
            }
        }
        MediaLink {
            objectName: "creditsRetry"
            visible: songCredits.status === Credits.Failed
            colors: section.colors
            tint: section.colors.mark
            text: qsTr("Try again")
            font.pixelSize: T.cardCredit
            onClicked: songCredits.retry()
        }
        MediaLink {
            objectName: "creditsLink"
            visible: songCredits.status === Credits.Unavailable && !!songCredits.link
            colors: section.colors
            tint: section.colors.mark
            text: qsTr("Add credits on MusicBrainz")
            font.pixelSize: T.cardCredit
            onClicked: Qt.openUrlExternally(songCredits.link)
        }
    }
}
