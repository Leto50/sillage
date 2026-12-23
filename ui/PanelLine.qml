import QtQuick

// A line of the lyrics in the right panel. The sung one is a fifth larger, yet the others stay
// where they are: its words wrap at the same places, and it grows around its own middle.
LyricLine {
    id: line
    // Background voices and the pauses between two verses are smaller. They do not grow, nor do
    // lyrics without timings.
    readonly property bool minor: modelData.secondary || modelData.gap
    readonly property int size: minor ? (T.tight ? 13 : 15) : T.tight ? 17 : 21
    readonly property int sungSize: minor || !list.synced ? size : T.tight ? 20 : 25
    readonly property int leading: Math.round(size * 1.29)
    // Room above the line. A background voice stays close to the line it accompanies.
    readonly property int above: !index ? 0 : modelData.secondary ? T.gap - 1
        : !list.synced ? T.gap : T.tight ? 16 : T.compact ? 19 : 23
    // From 0 at rest to 1 when sung.
    property real growth: sung ? 1 : 0
    Behavior on growth {
        enabled: T.slow > 0
        NumberAnimation {
            duration: T.slow
            easing.type: T.curve
        }
    }
    implicitHeight: blank ? T.pad : above + label.lineCount * leading
    opacity: focused || sung ? 1 : list.presence(y + above, y + height)

    // The words themselves answer the pointer. Only the keyboard cursor adds a mark.
    Rectangle {
        objectName: "lyricsCursor"
        visible: line.focused
        y: line.above
        width: T.border * 3
        height: Math.max(T.gap, parent.height - y)
        radius: width / 2
        color: T.focusRing
    }
    // Native glyphs, as on the fullscreen scene. They turn jagged when transformed, so both sizes
    // are drawn as they are, and only the way between them is a smooth texture.
    Text {
        id: label
        readonly property int drawn: line.growth > 0 ? line.sungSize : line.size
        // Some letters start before their own position or hang below their line. The padding keeps
        // them inside the texture.
        leftPadding: Math.ceil(line.sungSize * 0.3)
        rightPadding: leftPadding
        x: line.list.indent - leftPadding * scale
        readonly property real lift: lineCount * (lineHeight * scale - line.leading) / 2
        y: line.above - (scale === 1 ? Math.round(lift) : lift)
        width: (line.width - line.list.indent) * drawn / line.sungSize + leftPadding + rightPadding
        height: Math.ceil(lineCount * lineHeight) + T.gap
        text: line.words
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        font.family: T.family
        font.pixelSize: drawn
        font.weight: line.modelData.secondary ? Font.Medium : T.semibold
        font.letterSpacing: drawn * -0.022
        // Hinted letters would not keep their proportions, and could wrap elsewhere when they grow.
        font.hintingPreference: Font.PreferNoHinting
        lineHeightMode: Text.FixedHeight
        lineHeight: line.leading * drawn / line.size
        renderType: Text.NativeRendering
        color: T.text
        opacity: !line.list.synced || line.focused || line.lit ? 1
            : line.sung ? (line.modelData.secondary ? 0.82 : 1)
            : line.past ? (T.dusk ? 0.58 : 0.64) : 0.69
        transformOrigin: Item.TopLeft
        scale: line.growth > 0 ? (line.size + (line.sungSize - line.size) * line.growth) / line.sungSize : 1
        layer.enabled: scale !== 1
        layer.smooth: true
        Behavior on opacity {
            enabled: T.slow > 0
            NumberAnimation {
                duration: T.slow
                easing.type: T.curve
            }
        }
    }
}
