import QtQuick
import "Search.js" as Search

// Ends a page of results when the source may know more of them.
Item {
    id: limit
    property QtObject colors: T
    // Between the results and the text.
    property int space: 0
    readonly property var kinds: n.category === "all" ? Search.kinds : [n.category]
    readonly property bool capped: player.searchLimit > 0 && kinds.some(kind =>
        Search.ofKind(n.committedRows, kind).length >= player.searchLimit)
    readonly property string words: n.searches.lookup(n.query).more ? qsTr("The source has more results than shown.")
        : capped ? qsTr("This source returns up to %1 results per category. There may be more.")
                       .arg(player.searchLimit) : ""
    visible: !!words
    implicitHeight: words ? space + note.implicitHeight : 0
    LabelText {
        id: note
        objectName: "searchLimit"
        y: limit.space
        width: parent.width
        wrapMode: Text.Wrap
        color: limit.colors.dim
        font.pixelSize: T.cardCredit
        text: limit.words
    }
}
