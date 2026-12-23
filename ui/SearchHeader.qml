import QtQuick
import "Search.js" as Search

// The committed query, its category filters and the state of its results.
Column {
    id: header
    objectName: "searchHeader"
    property QtObject colors: T
    readonly property var categories: ["all"].concat(
        Search.kinds.filter(kind => player.searchKinds.includes(kind)))
    readonly property int shown: n.category === "all"
        ? n.committedRows.length : Search.ofKind(n.committedRows, n.category).length
    spacing: T.tight ? 11 : 20

    function label(kind) {
        return ({all: qsTr("All"), track: qsTr("Tracks"), artist: qsTr("Artists"),
                 album: qsTr("Albums"), playlist: qsTr("Playlists")})[kind];
    }
    // Only a header built by the choice of a filter takes over its focus.
    Component.onCompleted: if (n.focusedCategory) {
        filters.focusOn(n.focusedCategory);
        n.focusedCategory = "";
    }

    PageTitle {
        objectName: "searchTitle"
        width: parent.width
        colors: header.colors
        text: qsTr("Results for “%1”").arg(n.query)
        textFormat: Text.PlainText
    }
    Segments {
        id: filters
        colors: header.colors
        room: header.width
        prefix: "category-"
        choices: header.categories.map(kind => ({value: kind, text: header.label(kind)}))
        current: n.category
        onChosen: (value, byKey) => {
            n.focusedCategory = byKey ? value : "";
            n.showCategory(value);
        }
    }
    LabelText {
        objectName: "searchStatus"
        width: parent.width
        wrapMode: Text.Wrap
        color: header.colors.dim
        visible: !!text
        text: n.loading ? (header.shown ? qsTr("Refreshing results…")
                                        : qsTr("Searching for “%1”…").arg(n.query))
            : n.searchFailed ? qsTr("The search failed.")
            : header.shown ? "" : n.category === "all" ? qsTr("No results")
                                                       : qsTr("No results in this category")
        textFormat: Text.PlainText
    }
    PaneButton {
        objectName: "retrySearch"
        colors: header.colors
        visible: n.searchFailed && !n.loading
        text: qsTr("Try again")
        onClicked: n.refresh()
    }
}
