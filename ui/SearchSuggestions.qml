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
    // -1 keeps Enter submitting the query; rows.length is "Show all results".
    property int highlighted: -1
    readonly property int limit: 6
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

    width: Math.min(360, (parent?.Window.width ?? 360) - 2 * T.gap)
    height: Math.min(limit * T.track + T.row + T.gap + 2 * padding, selectorHeight)
    margins: T.gap
    padding: T.gap
    focus: false
    closePolicy: Popup.CloseOnPressOutsideParent
    background: Rectangle {
        color: T.sheet
        radius: T.radius * 1.8
        border.color: T.glassEdge
        border.width: T.border
    }
    contentItem: ColumnLayout {
        spacing: T.gap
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
                    readonly property string details: [T.kind(modelData.kind), modelData.artist,
                        modelData.kind === "album" ? modelData.year : ""].filter(Boolean).join(" · ")
                    width: ListView.view.width
                    height: T.track
                    padding: T.gap
                    focusPolicy: Qt.NoFocus
                    highlighted: popup.highlighted === index
                    Accessible.name: modelData.title + ", " + details
                    onClicked: popup.chosen(modelData)
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    MediaContext { entry: row.modelData }
                    background: Rectangle {
                        radius: T.radius
                        color: row.highlighted ? Qt.alpha(T.accent, 0.16)
                            : row.hovered ? T.hover : "transparent"
                        border.width: row.highlighted ? T.border : 0
                        border.color: T.focusRing
                    }
                    contentItem: RowLayout {
                        spacing: T.gap
                        Cover {
                            Layout.preferredWidth: T.row
                            Layout.preferredHeight: T.row
                            art: row.modelData.art || ""
                            round: row.modelData.kind === "artist"
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 0
                            LabelText {
                                objectName: "suggestionTitle"
                                Layout.fillWidth: true
                                text: row.modelData.title
                                textFormat: Text.PlainText
                                font.weight: Font.DemiBold
                            }
                            LabelText {
                                Layout.fillWidth: true
                                text: row.details
                                textFormat: Text.PlainText
                                color: T.dim
                                font.pixelSize: T.small
                            }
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
        ActionButton {
            objectName: "showAllResults"
            Layout.fillWidth: true
            focusPolicy: Qt.NoFocus
            text: qsTr("Show all results")
            glyph: "search"
            tint: T.accent
            active: popup.highlighted === popup.rows.length
            onClicked: popup.submitted()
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
