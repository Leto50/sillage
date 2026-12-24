import QtQuick
import QtQuick.Controls

// The title of the song that plays. It leads to the page of that song, which a station does not have.
MediaLink {
    id: link
    property var entry: n.now
    // The words only, not the empty line after them.
    implicitWidth: contentItem.natural
    enabled: n.canShowTrack && !!entry.key && entry.kind === "track"
    text: entry.title || ""
    label: T.named(entry)
    font.weight: T.semibold
    contentItem: TitleText {
        entry: link.entry
        text: link.text
        font: link.font
        color: link.hovered || link.visualFocus ? link.colors.accent : link.colors.text
    }
    ToolTip.visible: hovered && contentItem.cut()
    onClicked: n.showTrack(n.withMediaDetails(entry))
}
