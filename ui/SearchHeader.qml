import QtQuick
import "Search.js" as Search

// The committed query, its category filters and the state of its results.
Column {
    id: header
    objectName: "searchHeader"
    readonly property var entry: n.searches.lookup(n.query)
    readonly property var categories: ["all"].concat(
        Search.kinds.filter(kind => player.searchKinds.includes(kind)))
    readonly property int shown: n.category === "all"
        ? n.committedRows.length : Search.ofKind(n.committedRows, n.category).length
    readonly property bool capped: player.searchLimit > 0 && (n.category === "all"
        ? categories.slice(1).some(kind =>
            Search.ofKind(n.committedRows, kind).length >= player.searchLimit)
        : shown >= player.searchLimit)
    spacing: T.gap

    function label(kind) {
        return ({all: qsTr("All"), track: qsTr("Tracks"), artist: qsTr("Artists"),
                 album: qsTr("Albums"), playlist: qsTr("Playlists")})[kind];
    }

    LabelText {
        objectName: "searchTitle"
        width: parent.width
        text: qsTr("Results for “%1”").arg(n.query)
        textFormat: Text.PlainText
        font.pixelSize: T.heading
        font.bold: true
    }
    Flow {
        width: parent.width
        spacing: T.gap
        Repeater {
            model: header.categories
            delegate: ActionButton {
                required property string modelData
                objectName: "category-" + modelData
                tint: active ? T.mark : hovered ? T.text : T.dim
                focusPolicy: Qt.StrongFocus
                text: header.label(modelData)
                active: n.category === modelData
                Accessible.checked: active
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
                onClicked: {
                    n.focusedCategory = visualFocus ? modelData : "";
                    n.showCategory(modelData);
                }
                Component.onCompleted: if (n.focusedCategory === modelData) {
                    n.focusedCategory = "";
                    forceActiveFocus(Qt.TabFocusReason);
                }
            }
        }
    }
    LabelText {
        objectName: "searchStatus"
        width: parent.width
        wrapMode: Text.Wrap
        color: T.dim
        visible: !!text
        text: n.loading ? (header.shown ? qsTr("Refreshing results…")
                                        : qsTr("Searching for “%1”…").arg(n.query))
            : n.searchFailed ? qsTr("The search failed.")
            : header.shown ? "" : n.category === "all" ? qsTr("No results")
                                                       : qsTr("No results in this category")
        textFormat: Text.PlainText
    }
    ActionButton {
        objectName: "retrySearch"
        pill: true
        visible: n.searchFailed && !n.loading
        text: qsTr("Try again")
        onClicked: n.refresh()
    }
    LabelText {
        objectName: "searchLimit"
        width: parent.width
        wrapMode: Text.Wrap
        color: T.dim
        font.pixelSize: T.small
        visible: !!text
        text: header.entry.more ? qsTr("The source has more results than shown.")
            : header.capped ? qsTr("This source returns up to %1 results per category. There may be more.")
                                  .arg(player.searchLimit) : ""
    }
}
