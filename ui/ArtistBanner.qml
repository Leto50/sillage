import QtQuick

// The name of an artist at the foot of their wide photo, with the facts and the buttons under it.
Item {
    id: banner
    property QtObject colors: T
    required property var entry
    property Component facts
    property Component actions
    readonly property real nameSize: Math.max(T.tight ? 38 : 44, Math.min(100, Math.round(width * 0.072)))
    // A long name is smaller, so that it seldom needs a third line.
    readonly property int titleSize: Math.round(nameSize * (width > 0 && measure.advanceWidth > width * 1.6 ? 0.7 : 1))

    TextMetrics {
        id: measure
        text: banner.entry.title || ""
        font.family: T.family
        font.pixelSize: banner.nameSize
        font.weight: Font.Bold
    }
    Column {
        objectName: "featuredDetails"
        anchors.bottom: parent.bottom
        width: parent.width
        Item {
            width: parent.width
            height: name.lineCount * name.lineHeight + (T.tight ? 7 : 14)
            LabelText {
                id: name
                // Large letters start a little to the right of their box, and a fixed line height
                // leaves the text where the taller natural line puts it.
                x: Math.round(banner.titleSize * -0.045)
                y: Math.round(banner.titleSize * -0.17)
                width: parent.width - x
                text: banner.entry.title || ""
                textFormat: Text.PlainText
                color: banner.colors.text
                wrapMode: Text.Wrap
                maximumLineCount: 3
                verticalAlignment: Text.AlignTop
                font.pixelSize: banner.titleSize
                font.weight: Font.Bold
                font.letterSpacing: banner.titleSize * -0.052
                lineHeightMode: Text.FixedHeight
                lineHeight: Math.round(banner.titleSize * 1.02)
            }
        }
        Loader {
            width: parent.width
            sourceComponent: banner.facts
        }
        Item {
            width: 1
            height: T.tight ? 11 : 20
        }
        Loader {
            width: parent.width
            sourceComponent: banner.actions
        }
    }
}
