import QtQuick

// The title of an entry on one line, then its version, such as "Live", in a quieter ink. The title
// comes first: its version takes the room that is left, and none where it could not be read.
LabelText {
    id: title
    required property var entry
    property color quiet: T.dim
    // The width that shows both in full.
    readonly property int natural: Math.ceil(implicitWidth) + (version.text ? version.gap + version.full : 0)

    text: entry.title || ""
    textFormat: Text.PlainText
    // The version follows the words, whichever way they are written.
    horizontalAlignment: Text.AlignLeft
    font.weight: T.semibold

    // Whether a tooltip has more to say. Ask when it is needed: while a text finds its width, Qt
    // changes "truncated" without telling.
    function cut() {
        return truncated || version.width < version.full;
    }

    LabelText {
        id: version
        objectName: "titleVersion"
        readonly property int gap: 8
        readonly property int full: Math.ceil(implicitWidth)
        readonly property real room: title.width - x
        visible: !!text && room >= Math.min(full, 40)
        // No room is left when the title does not fit on the line.
        x: Math.ceil(title.implicitWidth) + gap
        width: Math.max(0, Math.min(full, room))
        anchors.baseline: title.baseline
        text: T.version(title.entry)
        textFormat: Text.PlainText
        color: title.quiet
        font.pixelSize: title.font.pixelSize
        font.letterSpacing: title.font.letterSpacing
    }
}
