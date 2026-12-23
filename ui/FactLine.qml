import QtQuick

// What is known about a page, on one line that wraps: names that lead somewhere, then plain facts.
Flow {
    id: facts
    property QtObject colors: T
    // Media references, which may have a page of their own.
    property var links: []
    property var notes: []
    property int fontSize: T.tight ? 13 : T.body
    // How the names read. Plain facts are quieter, unless they are names too.
    property int weight: Font.Medium
    property color ink: colors.dim
    // What follows a name at the end of a line: the icon of a link, or a comma.
    readonly property int tail: 12
    readonly property var items: links.map((link, index) => ({link, text: link.title, last: index === links.length - 1}))
        .concat(notes.filter(Boolean).map(text => ({text, link: null, last: true})))
    // The pieces can be created in any order.
    property int created: 0
    visible: items.length > 0

    Repeater {
        id: pieces
        model: facts.items
        onItemAdded: ++facts.created
        delegate: Row {
            id: fact
            required property var modelData
            required property int index
            readonly property bool linked: !!modelData.link && !!modelData.link.key && n.canBrowse
            Loader {
                sourceComponent: fact.linked ? link : plain
            }
            LabelText {
                visible: !fact.modelData.last
                text: ","
                rightPadding: 6
                color: facts.colors.dim
                font.pixelSize: facts.fontSize
            }
            // Nothing separates a fact from the next line.
            LabelText {
                objectName: "factDot"
                readonly property Item next: facts.created > 0 ? pieces.itemAt(fact.index + 1) : null
                visible: fact.modelData.last && fact.index + 1 < facts.items.length
                opacity: next && next.y === fact.y ? 1 : 0
                text: "·"
                leftPadding: 8
                rightPadding: 8
                color: facts.colors.dim
                font.pixelSize: facts.fontSize
            }
            Component {
                id: link
                Row {
                    MediaLink {
                        objectName: "mediaCredit"
                        colors: facts.colors
                        tint: facts.colors.text
                        text: fact.modelData.text
                        width: Math.min(implicitWidth, facts.width - facts.tail)
                        font.pixelSize: facts.fontSize
                        font.weight: facts.weight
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
                    width: Math.min(implicitWidth, facts.width - (fact.modelData.last ? 0 : facts.tail))
                    color: facts.ink
                    font.pixelSize: facts.fontSize
                    font.weight: fact.modelData.link ? facts.weight : Font.Normal
                }
            }
        }
    }
}
