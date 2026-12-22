import QtQuick

// What is known about a page, on one line that wraps: names that lead somewhere, then plain facts.
Flow {
    id: facts
    property QtObject colors: T
    // Media references, which may have a page of their own.
    property var links: []
    property var notes: []
    property int fontSize: T.tight ? 13 : T.body
    readonly property var items: links.map((link, index) => ({link, text: link.title, last: index === links.length - 1}))
        .concat(notes.filter(Boolean).map(text => ({text, link: null, last: true})))
    visible: items.length > 0

    Repeater {
        model: facts.items
        delegate: Row {
            id: fact
            required property var modelData
            required property int index
            readonly property bool linked: !!modelData.link && !!modelData.link.key && n.canBrowse
            LabelText {
                visible: fact.index > 0
                text: fact.modelData.link ? ",  " : "·"
                leftPadding: fact.modelData.link ? 0 : 8
                rightPadding: leftPadding
                color: facts.colors.dim
                font.pixelSize: facts.fontSize
            }
            Loader {
                sourceComponent: fact.linked ? link : plain
            }
            Component {
                id: link
                Row {
                    MediaLink {
                        objectName: "mediaCredit"
                        colors: facts.colors
                        tint: facts.colors.text
                        text: fact.modelData.text
                        width: Math.min(implicitWidth, facts.width - T.pad)
                        font.pixelSize: facts.fontSize
                        font.weight: Font.Medium
                        onClicked: n.open(fact.modelData.link)
                    }
                    // The icon has room on its right that the next separator does not need.
                    Item {
                        visible: fact.modelData.last
                        anchors.verticalCenter: parent.verticalCenter
                        width: 11
                        height: 15
                        Glyph {
                            x: 1
                            glyph: "chevron-right"
                            size: 15
                            color: facts.colors.text
                            opacity: 0.8
                        }
                    }
                }
            }
            Component {
                id: plain
                LabelText {
                    text: fact.modelData.text
                    textFormat: Text.PlainText
                    width: Math.min(implicitWidth, facts.width - T.pad)
                    color: facts.colors.dim
                    font.pixelSize: facts.fontSize
                }
            }
        }
    }
}
