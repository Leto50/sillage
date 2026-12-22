import Sillage 1.0
import QtQuick
import QtQuick.Controls
import "Artist.js" as Artist

// An artist: the latest release, the songs, the albums, the shorter releases, the artists close to
// them and a text about them. A source that knows less gets a shorter page.
Flickable {
    id: page
    objectName: "artistPage"
    property QtObject colors: T
    readonly property var artist: n.detailHeader()
    readonly property string subject: n.detail.key || ""
    readonly property real inner: width - 2 * T.margin
    readonly property bool slim: inner < 760
    readonly property int columns: T.cards(inner)
    readonly property real side: (inner - (columns - 1) * T.cardSpacing) / columns
    readonly property bool filled: catalog.count > 0 || albumRail.count > 0 || singleRail.count > 0
    // What arrives apart waits for the lists above it.
    readonly property bool settled: filled || !n.loading

    // The pictures of the artist decide the shape of the page. Wait for them a moment rather than
    // change it under the reader.
    readonly property bool described: {
        player.detailsRevision;
        return n.demo || !n.loading || !!player.resolvedMedia(subject).key;
    }
    property bool patient: true
    readonly property bool ready: described || !patient
    readonly property bool wide: !!artist.wideArt && hero.status !== Image.Error
    // The picture that colours the page. A photo that cannot be read leaves that to the portrait.
    readonly property string backdrop: !ready || (wide && hero.status !== Image.Ready) ? ""
        : wide ? artist.wideArt : artist.art || n.release.art || ""
    onSubjectChanged: {
        patient = true;
        if (ready)
            entrance.restart();
    }
    onReadyChanged: {
        entrance.stop();
        if (ready)
            entrance.start();
        else
            arrival = 0;
    }
    Component.onCompleted: if (ready)
        entrance.start()
    Timer {
        interval: 400
        running: !page.described && page.patient
        onTriggered: page.patient = false
    }
    property real arrival: 0
    NumberAnimation {
        id: entrance
        target: page
        property: "arrival"
        from: 0
        to: 1
        duration: T.slow * 2
        easing.type: T.curve
    }

    function show(part) {
        n.visit("detail", Object.assign({}, n.detail, {part}));
    }
    function capturePosition() {
        return {offset: contentY};
    }
    function restorePosition(position) {
        body.forceLayout();
        cancelFlick();
        contentY = position.offset;
        returnToBounds();
    }
    Connections {
        target: n
        function onNavigated() {
            page.cancelFlick();
            page.contentY = 0;
        }
    }
    FocusReveal { view: page }

    contentWidth: width
    contentHeight: body.y + body.height + T.pageBottom
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ThemeScrollBar {
        colors: page.colors
        topPadding: T.pageTop
    }

    ArtistPhoto {
        id: hero
        y: Math.min(page.contentY, height) * 0.5
        width: page.width
        height: Math.round(page.height * (T.tight ? 0.6 : 0.66))
        colors: page.colors
        art: page.ready && page.artist.wideArt || ""
        passed: page.contentY
    }

    Column {
        id: body
        x: T.margin
        width: page.inner
        spacing: T.tight ? 18 : 28
        opacity: page.arrival

        Loader {
            width: parent.width
            // The first section keeps a little more distance than the next ones.
            height: page.wide ? hero.height + (T.tight ? 2 : 6) : T.headTop + (item?.implicitHeight ?? 0) + (T.tight ? 0 : 2)
            active: page.ready
            sourceComponent: page.wide ? banner : header
            transform: Translate { y: T.fullMotion ? Math.round(10 * (1 - page.arrival)) : 0 }
        }
        LabelText {
            objectName: "artistStatus"
            visible: !page.filled
            text: n.loading ? qsTr("Loading…")
                : !sourceSession.connected && !n.demo ? "Connectez une source dans les réglages."
                : qsTr("Nothing to show yet.")
            color: page.colors.dim
        }
        Item {
            id: opening
            readonly property bool fresh: !!n.release.key
            // Not `songs.visible`, which is false for as long as this item is hidden.
            readonly property bool sung: catalog.count > 0
            readonly property real lead: fresh && !page.slim ? 2 * page.side + 2 * T.cardSpacing + 14 : 0
            visible: fresh || sung
            width: parent.width
            implicitHeight: Math.max(fresh ? newest.height : 0, sung ? songs.y + songs.height : 0)
            Item {
                id: newest
                visible: opening.fresh
                width: page.slim ? parent.width : 2 * page.side + T.cardSpacing
                height: release.y + release.height
                ShelfHead {
                    id: releaseHead
                    width: parent.width
                    colors: page.colors
                    text: qsTr("Latest release")
                }
                LatestRelease {
                    id: release
                    objectName: "latestRelease"
                    y: releaseHead.height
                    width: parent.width
                    colors: page.colors
                    coverSize: page.slim ? 112 : page.side
                    entry: n.release
                    onClicked: n.open(entry)
                    onPlay: n.play(entry)
                }
            }
            Item {
                id: songs
                visible: opening.sung
                x: opening.lead
                y: opening.fresh && page.slim ? newest.height + 22 : 0
                width: parent.width - x
                height: rows.y + rows.height
                // The rows are a little wider than the section, so that their covers line up with it.
                readonly property int bleed: 10
                readonly property int gutter: 20
                readonly property int across: width >= 1020 ? 3 : width >= 580 ? 2 : 1
                readonly property int limit: across === 3 ? 9 : across === 2 && !page.slim ? 8 : 4
                ShelfHead {
                    id: songsHead
                    objectName: "songsHead"
                    width: parent.width
                    colors: page.colors
                    text: catalog.first.popular ? qsTr("Top tracks") : qsTr("Tracks")
                    more: catalog.count > songs.limit
                    onOpened: page.show("tracks")
                }
                SongColumns {
                    id: places
                    width: rows.cellWidth - songs.gutter
                    form: SongColumns.Brief
                    hearts: n.hasFavorites
                }
                GridView {
                    id: rows
                    objectName: "artistSongs"
                    x: -songs.bleed
                    y: songsHead.height - 4
                    width: songs.width + 2 * songs.bleed + songs.gutter + 1
                    height: Math.ceil(Math.min(songs.limit, catalog.count) / songs.across) * cellHeight
                    cellWidth: (width - 1) / songs.across
                    cellHeight: places.height
                    interactive: false
                    cacheBuffer: 0
                    model: catalog
                    delegate: SongRow {
                        required property var modelData
                        required property int index
                        visible: index < songs.limit
                        colors: page.colors
                        columns: places
                        entry: modelData
                        width: places.width
                        current: !!entry.key && entry.key === n.now.key
                        onClicked: n.open(entry)
                    }
                }
            }
        }
        CardShelf {
            id: albums
            objectName: "albumShelf"
            width: parent.width
            colors: page.colors
            title: "Albums"
            model: albumRail
            expandable: true
            onOpened: page.show("albums")
            delegate: Record { shelf: albums }
        }
        CardShelf {
            id: singles
            objectName: "singleShelf"
            width: parent.width
            colors: page.colors
            title: qsTr("Singles and EPs")
            model: singleRail
            expandable: true
            onOpened: page.show("singles")
            delegate: Record { shelf: singles }
        }
        CardShelf {
            id: peers
            objectName: "peerShelf"
            width: parent.width
            colors: page.colors
            columns: Math.max(3, Math.round((width + T.cardSpacing) / (T.cardSpacing + (T.tight ? 92 : 160))))
            caption: 9 + Math.ceil(T.body * 1.37)
            title: qsTr("Similar artists")
            model: peerRail
            visible: count > 0 && page.settled
            delegate: ArtistCard {
                required property var modelData
                required property int index
                visible: index < peers.columns
                colors: page.colors
                width: peers.side
                entry: modelData
                onClicked: n.open(entry)
            }
        }
        Item {
            objectName: "artistStory"
            visible: page.settled && (!!page.artist.biography || page.artist.formed > 0 || page.artist.born > 0)
            width: parent.width
            implicitHeight: story.y + story.height
            ShelfHead {
                id: storyHead
                width: parent.width
                colors: page.colors
                text: qsTr("About")
            }
            Story {
                id: story
                y: storyHead.height
                width: parent.width
                height: implicitHeight
                colors: page.colors
                text: page.artist.biography || ""
                facts: [
                    {name: qsTr("Formed"), value: page.artist.formed ? String(page.artist.formed) : ""},
                    {name: qsTr("Born"), value: page.artist.born ? String(page.artist.born) : ""},
                    {name: qsTr("Genres"), value: Artist.genres(page.artist, 5).join(", ")}
                ].filter(fact => fact.value)
            }
        }
    }

    // All releases have the same artist, so a card tells the year instead.
    component Record: AlbumCard {
        required property var modelData
        required property int index
        required property CardShelf shelf
        visible: index < shelf.columns
        colors: page.colors
        width: shelf.side
        height: shelf.side + shelf.caption
        lines: 1
        entry: modelData
        note: modelData.year ? String(modelData.year) : T.release(modelData.albumType)
        onClicked: n.open(entry)
        onPlay: n.play(entry)
    }
    Component {
        id: factLine
        FactLine {
            colors: page.colors
            fontSize: page.wide && !T.tight ? T.body + 1 : T.tight ? 13 : T.body
            notes: Artist.genres(page.artist, 2).concat(T.albums(albumRail.count))
        }
    }
    Component {
        id: buttons
        EntityActions {
            colors: page.colors
            entry: page.artist
            onPhoto: page.wide
            ready: catalog.count > 0
            onPlay: shuffle => n.play(page.artist, shuffle)
        }
    }
    Component {
        id: header
        Item {
            implicitHeight: words.height
            EntityHeader {
                id: words
                y: T.headTop
                width: parent.width
                colors: page.colors
                entry: page.artist
                facts: factLine
                actions: buttons
            }
        }
    }
    Component {
        id: banner
        Item {
            ArtistBanner {
                width: parent.width
                height: hero.height
                colors: page.colors
                entry: page.artist
                facts: factLine
                actions: buttons
            }
        }
    }
}
