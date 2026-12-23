import Sillage 1.0
import QtQuick
import QtQuick.Controls
import "Demo.js" as Demo

// One song: what identifies it, its loudness from start to end, who made it, where the source plays it
// from and the albums it appears on. A source that knows less gets a shorter page.
Flickable {
    id: page
    property QtObject colors: T
    objectName: "trackDetail"
    // The row that opened the page, completed by the source's full description when it arrives.
    readonly property var entry: {
        // Navigation changes the subject before it replaces this page.
        const base = n.detail.kind === "track" ? n.detail : ({});
        if (n.demo || !base.key)
            return Object.assign({sources: Demo.sources(base)}, base);
        player.detailsRevision;
        const resolved = player.resolvedMedia(base.key);
        const merged = Object.assign({}, base);
        for (const field in resolved) {
            const value = resolved[field];
            const empty = value === undefined || value === null || value === "" || value === 0
                || (Array.isArray(value) && !value.length) || (field === "album" && !value.key);
            if (!empty && field !== "key")
                merged[field] = value;
        }
        return merged;
    }
    readonly property bool current: n.playsNow(entry.key)
    readonly property real inner: width - 2 * T.margin
    readonly property bool slim: inner < 760
    readonly property bool shown: visible && Window.visibility !== Window.Minimized
        && Window.visibility !== Window.Hidden
    readonly property real position: current ? (n.demo ? 62 : player.position) : 0

    // The source's description carries the identifiers that name the recording without a guess.
    // A source that does not answer soon still gets a search by title.
    property string waitedKey: ""
    readonly property string subject: entry.key || ""
    readonly property var artists: (entry.artists || []).filter(artist => artist.title)

    function credit() {
        if (n.demo)
            songCredits.preview(Demo.credits(entry));
        else if (!entry.key || waitedKey === entry.key || player.resolvedMedia(entry.key).key)
            songCredits.inspect(entry);
        else
            songCredits.inspect({});
    }
    function inspect() {
        if (n.demo) {
            const sample = Demo.analysis(entry);
            trackAnalysis.preview(entry.key || "", sample.energy, entry.duration || 0, sample.bpm,
                                  sample.key, qsTr("Synthetic demo analysis"));
        } else {
            trackAnalysis.inspect(entry.key || "", entry.duration || 0);
        }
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
    FocusReveal { view: page }

    onEntryChanged: {
        inspect();
        credit();
    }
    onWaitedKeyChanged: credit()
    onSubjectChanged: patience.restart()
    Component.onCompleted: {
        inspect();
        credit();
    }
    Timer {
        id: patience
        interval: 4000
        running: true
        onTriggered: page.waitedKey = page.subject
    }
    Component.onDestruction: {
        // A destroyed Binding does not restore the flags, and no other view shows this engine.
        trackAnalysis.detailsEnabled = false;
        trackAnalysis.waveformEnabled = false;
        songCredits.inspect({});
        if (n.demo)
            songCredits.preview([]);
        if (n.demo)
            trackAnalysis.preview("", [], 0, 0, "", "");
        else
            trackAnalysis.inspect("", 0);
    }
    Binding {
        target: trackAnalysis
        property: "detailsEnabled"
        value: page.shown
    }
    Binding {
        target: trackAnalysis
        property: "waveformEnabled"
        value: page.shown
    }

    contentWidth: width
    contentHeight: body.y + body.height + T.pageBottom
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ThemeScrollBar {
        colors: page.colors
        topPadding: T.pageTop
    }

    Column {
        id: body
        x: T.margin
        y: T.headTop
        width: page.inner
        spacing: T.tight ? 18 : 30

        EntityHeader {
            width: parent.width
            colors: page.colors
            entry: page.entry
            lift: T.tight ? 12 : 20
            facts: SongSpecs {
                colors: page.colors
                entry: page.entry
            }
            actions: EntityActions {
                id: buttons
                colors: page.colors
                entry: page.entry
                ready: page.entry.playable !== false
                canShuffle: false
                playing: page.current && n.playing
                onPlay: page.current ? n.cmd(Source.Toggle) : n.play(page.entry, false, false)
                PaneButton {
                    objectName: "trackLyrics"
                    visible: page.current && n.canLyrics
                    colors: page.colors
                    width: buttons.roomy ? implicitContentWidth + 2 * (T.tight ? 13 : T.pad) : height
                    height: T.tight ? 33 : 39
                    glyph: "mic-vocal"
                    active: n.panel && n.lyricsPanel
                    text: buttons.roomy ? qsTr("Lyrics") : ""
                    hint: buttons.roomy ? "" : qsTr("Lyrics")
                    font.pixelSize: T.body - (T.tight ? 1 : 0)
                    onClicked: n.showLyrics()
                }
                PaneButton {
                    objectName: "trackShare"
                    visible: !!page.entry.link
                    colors: page.colors
                    bare: true
                    width: height
                    height: T.tight ? 33 : 39
                    glyph: "share"
                    hint: qsTr("Copy link")
                    onClicked: n.share(page.entry.link)
                }
            }
        }
        SongWave {
            objectName: "songWave"
            width: parent.width
            colors: page.colors
            entry: page.entry
            current: page.current
            position: page.position
        }
        Item {
            id: behind
            readonly property bool beside: !page.slim && credits.shown && editions.shown
            visible: credits.shown || editions.shown
            width: parent.width
            height: Math.max(credits.shown ? credits.height : 0, editions.shown ? editions.y + editions.height : 0)
            SongCredits {
                id: credits
                objectName: "songCredits"
                // An item reads as hidden while its parent is, so the parent asks this instead.
                readonly property bool shown: songCredits.status !== Credits.Idle
                width: behind.beside ? (parent.width - 44) * 2 / 3 : parent.width
                height: implicitHeight
                colors: page.colors
                slim: page.slim
                artists: page.artists
                taggable: (page.entry.sources || []).some(source => source.local)
            }
            SongEditions {
                id: editions
                objectName: "songEditions"
                readonly property bool shown: list.length > 0
                readonly property var list: page.entry.sources || []
                x: behind.beside ? credits.width + 44 : 0
                y: credits.shown && !behind.beside ? credits.height + body.spacing : 0
                width: parent.width - x
                height: implicitHeight
                colors: page.colors
                editions: list
            }
        }
        CardShelf {
            id: albums
            objectName: "songAlbums"
            width: parent.width
            colors: page.colors
            title: qsTr("Albums")
            model: albumRail
            whole: true
            delegate: AlbumCard {
                required property var modelData
                colors: page.colors
                width: albums.side
                height: albums.side + albums.caption
                lines: 1
                entry: modelData
                note: modelData.year ? String(modelData.year) : ""
                onClicked: n.open(entry)
                onPlay: n.play(entry)
            }
        }
    }
}
