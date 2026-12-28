import QtQuick
import QtQuick.Controls
import "Search.js" as Search

// The "All" category: the closest result, a few songs, then one row of every other kind.
Flickable {
    id: view
    objectName: "searchOverview"
    property QtObject colors: T
    readonly property real inner: width - 2 * T.margin
    readonly property bool slim: inner < 760 || T.tight
    readonly property var topMatch: Search.bestMatch(n.committedRows, n.query)
    readonly property var songs: others("track")
    readonly property int sample: 4

    // The closest result is not repeated under its own kind.
    function others(kind) {
        return Search.ofKind(n.committedRows, kind)
            .filter(row => row.kind !== topMatch?.kind || row.key !== topMatch.key);
    }
    function capturePosition() {
        return {offset: contentY};
    }
    function restorePosition(position) {
        body.forceLayout();
        cancelFlick();
        // The songs are at the top.
        contentY = position.offset ?? 0;
        returnToBounds();
    }
    function focusSearchResults() {
        const target = closest.item ?? rows.itemAt(0);
        if (target)
            target.forceActiveFocus(Qt.TabFocusReason);
        else
            [artists, albums, playlists].find(shelf => shelf.count > 0)?.focusFirst();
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
    FocusReveal { view: view }

    contentWidth: width
    contentHeight: body.y + body.height + T.pageBottom
    clip: true
    ScrollBar.vertical: ThemeScrollBar {
        colors: view.colors
        topPadding: T.pageTop
    }

    Column {
        id: body
        x: T.margin
        y: T.titleTop
        width: view.inner
        spacing: T.tight ? 20 : T.shelfSpacing
        SearchHeader {
            width: parent.width
            colors: view.colors
        }
        Item {
            id: first
            // Not the visibility of the two parts, which is false for as long as this item is hidden.
            readonly property bool sung: view.songs.length > 0
            readonly property bool split: closest.active && sung && !view.slim
            visible: closest.active || sung
            width: parent.width
            implicitHeight: Math.max(closest.active ? best.height : 0, sung ? songList.y + songList.height : 0)
            Item {
                id: best
                visible: closest.active
                width: first.split ? (parent.width - 22) / 2.24 : parent.width
                height: closest.y + closest.height
                ShelfHead {
                    id: bestHead
                    width: parent.width
                    colors: view.colors
                    text: qsTr("Best result")
                }
                Loader {
                    id: closest
                    y: bestHead.height
                    width: parent.width
                    active: !!view.topMatch
                    sourceComponent: TopMatch {
                        colors: view.colors
                        small: view.slim
                        entry: view.topMatch || ({})
                        onClicked: n.open(entry)
                    }
                }
            }
            Item {
                id: songList
                objectName: "section-track"
                visible: first.sung
                x: first.split ? best.width + 22 : 0
                y: closest.active && !first.split ? best.height + 20 : 0
                width: parent.width - x
                height: list.y + list.height
                ShelfHead {
                    id: songsHead
                    width: parent.width
                    colors: view.colors
                    text: qsTr("Tracks")
                    more: view.songs.length > view.sample
                    onOpened: n.showCategory("track")
                }
                // Beside the closest result, a song names its artist under its title. On their own,
                // the songs have the columns of a library page.
                SongColumns {
                    id: places
                    width: list.width
                    form: closest.active ? SongColumns.Brief : SongColumns.Library
                    hearts: n.hasFavorites
                }
                Column {
                    id: list
                    // The rows are a little wider than the section, so that their covers line up with it.
                    readonly property int bleed: places.brief ? places.pad : 0
                    x: -bleed
                    y: songsHead.height - (places.brief ? 4 : 0)
                    width: songList.width + 2 * bleed
                    spacing: places.brief ? 0 : 2
                    SongNames {
                        width: parent.width
                        visible: !places.brief
                        colors: view.colors
                        columns: places
                    }
                    // The rows and the cards count the results, so they stay when these come again, as they
                    // do after a new favorite.
                    Repeater {
                        id: rows
                        model: Math.min(view.songs.length, view.sample)
                        delegate: SongRow {
                            required property int index
                            colors: view.colors
                            columns: places
                            credited: true
                            banded: index % 2 === 0
                            entry: view.songs[index] ?? ({})
                            width: list.width
                            current: n.playsNow(entry.key)
                            pickable: true
                            onClicked: n.open(entry)
                        }
                    }
                }
            }
        }
        component Shelf: CardShelf {
            required property string kind
            readonly property var results: view.others(kind)
            objectName: "section-" + kind
            width: parent.width
            colors: view.colors
            model: results.length
            expandable: true
            onOpened: n.showCategory(kind)
        }
        component Record: AlbumCard {
            required property int index
            required property Shelf shelf
            visible: index < shelf.columns
            colors: view.colors
            width: shelf.side
            height: shelf.side + shelf.caption
            lines: 1
            entry: shelf.results[index] ?? ({})
            onClicked: n.open(entry)
        }
        Shelf {
            id: artists
            kind: "artist"
            title: qsTr("Artists")
            columns: Math.max(3, Math.round((width + T.cardSpacing) / (T.cardSpacing + (T.tight ? 92 : 160))))
            caption: 9 + Math.ceil(T.body * 1.37)
            delegate: ArtistCard {
                required property int index
                visible: index < artists.columns
                colors: view.colors
                width: artists.side
                entry: artists.results[index] ?? ({})
                onClicked: n.open(entry)
            }
        }
        Shelf {
            id: albums
            kind: "album"
            title: qsTr("Albums")
            delegate: Record { shelf: albums }
        }
        Shelf {
            id: playlists
            kind: "playlist"
            title: qsTr("Playlists")
            delegate: Record { shelf: playlists }
        }
        SearchLimit {
            width: parent.width
            colors: view.colors
        }
    }
}
