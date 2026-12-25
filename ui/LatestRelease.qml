import QtQuick

// The newest release of an artist: its cover, then when it came out, its name and what it is.
MediaCard {
    id: release
    required property int coverSize
    readonly property string released: {
        const date = entry.releaseDate ? new Date(entry.releaseDate + "T00:00:00") : null;
        return date && !isNaN(date) ? date.toLocaleDateString(Qt.locale(), "d MMMM yyyy")
                                    : entry.year ? String(entry.year) : "";
    }
    implicitHeight: coverSize
    CardCover {
        id: cover
        width: release.coverSize
        card: release
    }
    Column {
        anchors.verticalCenter: parent.verticalCenter
        x: release.coverSize + T.cardSpacing
        width: parent.width - x
        LabelText {
            width: parent.width
            text: release.released
            color: release.colors.dim
            font.pixelSize: T.cardCredit
        }
        LabelText {
            width: parent.width
            topPadding: 5
            bottomPadding: 4
            text: release.entry.title || ""
            textFormat: Text.PlainText
            color: release.colors.text
            wrapMode: Text.Wrap
            maximumLineCount: 3
            font.pixelSize: T.mediaTitle
            font.weight: Font.Bold
            font.letterSpacing: -0.3
        }
        LabelText {
            objectName: "latestReleaseKind"
            width: parent.width
            text: [T.release(release.entry.albumType), T.version(release.entry)].filter(Boolean).join("  ·  ")
            textFormat: Text.PlainText
            color: release.colors.dim
            font.pixelSize: T.cardCredit
        }
    }
}
