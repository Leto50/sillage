import QtQuick

// A text about an artist, with a few facts on its right. A long text opens on demand.
Item {
    id: story
    property QtObject colors: T
    property string text: ""
    // Pairs of name and value.
    property var facts: []
    property bool open: false
    readonly property bool slim: width < 760
    readonly property int gap: slim ? T.pad : 56
    onTextChanged: open = false
    implicitHeight: slim ? words.height + (words.visible && table.visible ? gap : 0) + table.height
        : Math.max(words.height, table.height)

    Column {
        id: words
        visible: !!story.text
        // Lines longer than this are hard to follow.
        width: Math.min(story.slim ? story.width : story.width - (table.visible ? table.width + story.gap : 0),
                        measure.advanceWidth * 68)
        spacing: T.gap
        TextMetrics {
            id: measure
            font: body.font
            text: "0"
        }
        Item {
            width: parent.width
            height: body.lineCount * body.lineHeight
            LabelText {
                id: body
                objectName: "storyText"
                width: parent.width
                text: story.text
                textFormat: Text.PlainText
                color: story.colors.dim
                wrapMode: Text.Wrap
                verticalAlignment: Text.AlignTop
                maximumLineCount: story.open ? 100000 : 7
                lineHeightMode: Text.FixedHeight
                lineHeight: Math.round(T.body * 1.65)
            }
        }
        MediaLink {
            objectName: "storyToggle"
            visible: story.open || body.truncated
            colors: story.colors
            tint: story.colors.mark
            text: story.open ? qsTr("Show less") : qsTr("Read more")
            font.pixelSize: T.cardCredit
            font.weight: Font.Medium
            onClicked: story.open = !story.open
        }
    }
    Column {
        id: table
        visible: story.facts.length > 0
        x: story.slim ? 0 : story.width - width
        y: story.slim && words.visible ? words.height + story.gap : 0
        // Every name has the width of the longest one.
        property real names: 0
        spacing: 7
        Repeater {
            model: story.facts
            delegate: Row {
                id: fact
                required property var modelData
                spacing: 20
                LabelText {
                    width: Math.max(implicitWidth, table.names)
                    text: fact.modelData.name
                    color: story.colors.dim
                    onImplicitWidthChanged: table.names = Math.max(table.names, implicitWidth)
                    Component.onCompleted: table.names = Math.max(table.names, implicitWidth)
                }
                LabelText {
                    width: Math.min(implicitWidth, story.slim ? story.width - table.names - fact.spacing
                                                              : story.width * 0.3)
                    text: fact.modelData.value
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    color: story.colors.text
                    font.weight: Font.Medium
                }
            }
        }
    }
}
