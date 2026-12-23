import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Search.js" as Search

// A bounded, non-modal selector. Its size is the same in every state to avoid layout jumps.
Popup {
    id: popup
    objectName: "searchSuggestions"
    property string query: ""
    property real selectorHeight: 0
    // -1 keeps Enter submitting the query; rows.length is "All results".
    property int highlighted: -1
    readonly property int limit: 6
    readonly property int rowHeight: 50
    readonly property var entry: n.searches.lookup(query)
    // Rows belong to this query, so they stay up while it is being refreshed.
    readonly property var rows: Search.suggestions(entry.rows, query, limit)
    readonly property var highlightedItem: rows[highlighted] || null
    readonly property string signature: query + "\n" + rows.map(row => row.key).join("\n")
    signal chosen(var item)
    signal submitted

    onSignatureChanged: highlighted = -1
    onAboutToShow: highlighted = -1

    function move(step) {
        highlighted = Math.max(-1, Math.min(rows.length, highlighted + step));
        if (highlighted >= 0 && highlighted < rows.length)
            list.positionViewAtIndex(highlighted, ListView.Contain);
    }
    function showMenu() {
        const row = list.itemAtIndex(highlighted);
        if (row)
            mediaMenu.showFor(row.modelData, row, null, false);
    }

    width: Math.min(T.tight ? 350 : 384, (parent?.Window.width ?? 384) - 2 * T.gap)
    height: Math.min(limit * rowHeight + line.height + all.height + 2 * padding, selectorHeight)
    margins: T.gap
    padding: 7
    focus: false
    closePolicy: Popup.CloseOnPressOutsideParent
    background: PopupGlass {}
    component Plate: Rectangle {
        property bool lit
        property bool focused
        radius: T.radius
        color: lit || focused ? T.lit : "transparent"
        border.width: focused ? T.focusWidth : 0
        border.color: T.focusRing
    }
    contentItem: ColumnLayout {
        spacing: 0
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            ListView {
                id: list
                objectName: "suggestionList"
                anchors.fill: parent
                clip: true
                model: popup.rows
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ThemeScrollBar {}
                delegate: ItemDelegate {
                    id: row
                    objectName: "suggestion"
                    required property var modelData
                    required property int index
                    readonly property string kind: T.kind(modelData.kind)
                    readonly property color quiet: hovered || highlighted ? T.text : T.dim
                    width: ListView.view.width
                    height: popup.rowHeight
                    padding: 0
                    focusPolicy: Qt.NoFocus
                    highlighted: popup.highlighted === index
                    Accessible.name: [modelData.title, [kind, modelData.artist,
                        modelData.kind === "album" ? modelData.year : ""].filter(Boolean).join(" · ")].join(", ")
                    onClicked: popup.chosen(modelData)
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    MediaContext { entry: row.modelData }
                    background: Plate {
                        lit: row.hovered
                        focused: row.highlighted
                    }
                    contentItem: Item {
                        Portrait {
                            id: face
                            x: 8
                            anchors.verticalCenter: parent.verticalCenter
                            width: 36
                            height: width
                            corner: 7
                            round: row.modelData.kind === "artist"
                            name: row.modelData.title || ""
                            art: row.modelData.art || ""
                        }
                        Column {
                            anchors.left: face.right
                            anchors.leftMargin: 12
                            anchors.right: kindLabel.left
                            anchors.rightMargin: 12
                            anchors.verticalCenter: parent.verticalCenter
                            LabelText {
                                objectName: "suggestionTitle"
                                width: parent.width
                                text: row.modelData.title
                                textFormat: Text.PlainText
                                font.weight: T.semibold
                            }
                            LabelText {
                                width: parent.width
                                visible: !!text
                                text: row.modelData.artist || ""
                                textFormat: Text.PlainText
                                color: row.quiet
                                font.pixelSize: T.cardCredit
                            }
                        }
                        LabelText {
                            id: kindLabel
                            anchors.right: parent.right
                            anchors.rightMargin: 11
                            anchors.verticalCenter: parent.verticalCenter
                            text: row.kind
                            color: row.quiet
                            font.pixelSize: T.small
                        }
                    }
                }
            }
            LabelText {
                objectName: "suggestionStatus"
                anchors.centerIn: parent
                width: parent.width - 2 * T.pad
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                color: T.dim
                visible: !popup.rows.length
                text: popup.entry.status === "failed" ? qsTr("Search failed. Press Enter to retry.")
                    : popup.entry.status === "ready" ? qsTr("No results") : qsTr("Searching…")
            }
        }
        Item {
            id: line
            Layout.fillWidth: true
            implicitHeight: 13
            Rectangle {
                x: 11
                y: 6
                width: parent.width - 2 * x
                height: T.border
                color: T.hair
            }
        }
        ItemDelegate {
            id: all
            objectName: "showAllResults"
            // Enter shows all results until the arrow keys choose one.
            readonly property bool next: !popup.highlightedItem
            Layout.fillWidth: true
            implicitHeight: 36
            padding: 0
            focusPolicy: Qt.NoFocus
            highlighted: popup.highlighted === popup.rows.length
            text: qsTr("All results")
            onClicked: popup.submitted()
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            background: Plate {
                lit: all.hovered
                focused: all.highlighted
            }
            contentItem: Item {
                Glyph {
                    id: lens
                    x: 11
                    anchors.verticalCenter: parent.verticalCenter
                    glyph: "search"
                    size: 17
                    color: T.dim
                }
                LabelText {
                    anchors.left: lens.right
                    anchors.leftMargin: 12
                    anchors.verticalCenter: parent.verticalCenter
                    text: all.text
                    font.weight: Font.Medium
                }
                KeyCap {
                    objectName: "enterKey"
                    anchors.right: parent.right
                    anchors.rightMargin: 11
                    anchors.verticalCenter: parent.verticalCenter
                    visible: all.next
                    text: qsTr("Enter")
                }
            }
        }
    }
    enter: Transition {
        enabled: T.fast > 0
        NumberAnimation {
            property: "opacity"
            from: 0
            to: 1
            duration: T.fast
            easing.type: T.curve
        }
    }
    exit: Transition {
        enabled: T.fast > 0
        NumberAnimation {
            property: "opacity"
            from: 1
            to: 0
            duration: T.fast
            easing.type: T.curve
        }
    }
}
