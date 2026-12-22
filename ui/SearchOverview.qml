import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Search.js" as Search

// The "All" category: a bounded sample of every kind, with access to each full category.
Flickable {
    id: view
    objectName: "searchOverview"
    readonly property var topMatch: Search.bestMatch(n.committedRows, n.query)
    readonly property var tracks: Search.ofKind(n.committedRows, "track")
    readonly property int trackSample: 5
    readonly property int columns: Math.max(3, Math.floor((body.width + T.pad) / T.cardMinWidth))

    function capturePosition() {
        return {offset: contentY, index: -1, count: 0};
    }
    function restorePosition(position) {
        body.forceLayout();
        cancelFlick();
        contentY = position.offset;
        returnToBounds();
    }
    function focusSearchResults() {
        let target = topMatch ? topCard.item : trackRows.itemAt(0);
        for (let index = 0; !target && index < sections.count; ++index)
            target = sections.itemAt(index).firstCard;
        target?.forceActiveFocus(Qt.TabFocusReason);
    }
    // Keep the keyboard focus visible between the toolbar and the player.
    function reveal(item) {
        let parent = item;
        while (parent && parent !== body)
            parent = parent.parent;
        if (!parent)
            return;
        const top = item.mapToItem(contentItem, 0, 0).y;
        const bottom = top + item.height + T.pageBottom;
        const highest = top - T.pageTop - T.pad;
        if (top < contentY + T.pageTop)
            contentY = highest;
        else if (bottom > contentY + height)
            contentY = Math.min(highest, bottom - height);
        returnToBounds();
    }
    // A new search reuses this view: start at the top. Back restores its position afterwards.
    function positionAtBeginning() {
        cancelFlick();
        contentY = 0;
    }
    Connections {
        target: n
        function onNavigated() {
            Qt.callLater(view.positionAtBeginning);
        }
    }
    Connections {
        target: view.Window.window
        function onActiveFocusItemChanged() {
            view.reveal(view.Window.window.activeFocusItem);
        }
    }

    contentWidth: width
    contentHeight: body.y + body.height + T.pageBottom
    clip: true
    ScrollBar.vertical: ThemeScrollBar { topPadding: T.pageTop }

    component SectionTitle: RowLayout {
        id: title
        property string text
        property string kind
        property int total: 0
        property int shown: 0
        width: parent.width
        LabelText {
            Layout.fillWidth: true
            text: title.text
            font.pixelSize: T.heading
            font.bold: true
        }
        ActionButton {
            objectName: "showAll-" + title.kind
            visible: title.total > title.shown
            focusPolicy: Qt.StrongFocus
            text: qsTr("Show all %1").arg(title.total)
            tint: T.accent
            onClicked: n.showCategory(title.kind)
        }
    }

    Column {
        id: body
        x: T.margin
        y: T.pageTop
        width: view.width - 2 * T.margin
        spacing: T.pad
        SearchHeader {
            id: header
            width: parent.width
        }
        LabelText {
            visible: !!view.topMatch
            text: qsTr("Closest title match")
            font.pixelSize: T.heading
            font.bold: true
        }
        Loader {
            id: topCard
            width: Math.min(parent.width, 560)
            active: !!view.topMatch
            visible: active
            sourceComponent: TopMatch {
                entry: view.topMatch || ({})
                onClicked: entry.kind === "track" ? n.play(entry, false, false) : n.open(entry)
            }
        }
        SectionTitle {
            visible: view.tracks.length > 0
            text: header.label("track")
            kind: "track"
            total: view.tracks.length
            shown: view.trackSample
        }
        Column {
            width: parent.width
            Repeater {
                id: trackRows
                model: view.tracks.slice(0, view.trackSample)
                delegate: Track {
                    required property var modelData
                    required property int index
                    entry: modelData
                    width: body.width
                    alternate: index % 2 === 0
                    current: entry.key === n.now.key && !!entry.key
                    onClicked: n.play(entry, false, false)
                }
            }
        }
        Repeater {
            id: sections
            model: ["artist", "album", "playlist"]
            delegate: Column {
                id: section
                required property string modelData
                readonly property var rows: Search.ofKind(n.committedRows, modelData)
                readonly property Item firstCard: cards.count ? cards.itemAt(0) : null
                objectName: "section-" + modelData
                visible: rows.length > 0
                width: body.width
                spacing: T.pad
                SectionTitle {
                    text: header.label(section.modelData)
                    kind: section.modelData
                    total: section.rows.length
                    shown: view.columns
                }
                Row {
                    spacing: T.pad
                    Repeater {
                        id: cards
                        model: section.rows.slice(0, view.columns)
                        delegate: AlbumCard {
                            required property var modelData
                            width: (body.width - (view.columns - 1) * T.pad) / view.columns
                            height: width + (section.modelData === "artist" ? T.cardNameHeight
                                                                            : T.cardCaptionHeight)
                            entry: modelData
                            onClicked: n.open(entry)
                            onPlay: n.play(entry, false, false)
                        }
                    }
                }
            }
        }
    }
}
