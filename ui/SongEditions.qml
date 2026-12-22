import QtQuick

// Where the source can play the song from, and how it sounds there.
Item {
    id: section
    property QtObject colors: T
    property var editions: []
    visible: editions.length > 0
    implicitHeight: head.height + list.height

    function quality(edition) {
        const parts = [edition.format ? edition.format.toUpperCase() : ""];
        if (edition.lossless && edition.bitDepth)
            parts.push(qsTr("%1 bit").arg(edition.bitDepth));
        if (edition.lossless && edition.sampleRate) {
            const rate = edition.sampleRate / 1000;
            parts.push(qsTr("%1 kHz").arg(rate.toLocaleString(Qt.locale(), "f", rate % 1 ? 1 : 0)));
        }
        if (!edition.lossless && edition.bitRate)
            parts.push(qsTr("%1 kbps").arg(edition.bitRate));
        if (!edition.available)
            parts.push(qsTr("Unavailable"));
        return parts.filter(Boolean).join(", ");
    }

    ShelfHead {
        id: head
        width: parent.width
        colors: section.colors
        text: qsTr("Available on")
    }
    Column {
        id: list
        y: head.height
        width: parent.width
        spacing: 11
        Repeater {
            model: section.editions
            Column {
                id: edition
                objectName: "trackSource"
                required property var modelData
                width: list.width
                opacity: modelData.available ? 1 : 0.6
                Accessible.role: Accessible.StaticText
                Accessible.name: [modelData.provider, section.quality(modelData)].filter(Boolean).join(", ")
                LabelText {
                    width: parent.width
                    text: edition.modelData.provider
                    textFormat: Text.PlainText
                    color: section.colors.text
                    font.weight: T.semibold
                }
                LabelText {
                    objectName: "sourceQuality"
                    width: parent.width
                    visible: !!text
                    text: section.quality(edition.modelData)
                    color: section.colors.dim
                    font.pixelSize: T.cardCredit
                }
            }
        }
    }
}
