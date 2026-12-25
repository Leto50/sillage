import Sillage 1.0
import QtQuick
import "Artist.js" as Artist
import "Demo.js" as Demo
import "Search.js" as Search

PlayerState {
    id: n
    objectName: "navigation"
    readonly property var sections: ({albums: Source.Albums, artists: Source.Artists,
        tracks: Source.Tracks, playlists: Source.Playlists, search: Source.Search, detail: Source.Detail})

    property string page: canHome ? "home" : "settings"
    // The view that shows the page. It changes once per navigation, after everything it reads.
    property string view: viewOfPage()
    // What an artist released, by the name of its shelf.
    readonly property var releases: ({albums: albumRail, singles: singleRail, compilations: compilationRail})
    // All tracks of an artist or one of these shelves, on a page of its own.
    readonly property string part: page === "detail" && detail.part || ""
    property var history: []
    property var future: []
    // The committed search. The text being typed stays in the search field.
    property string query: ""
    property string category: "all"
    // Filter chosen from the keyboard, to focus again once its view is built.
    property string focusedCategory: ""
    property var committedRows: []
    property bool searchFailed: false
    property SearchStore searches: SearchStore {
        demo: n.demo
        nextTicket: () => player.ticket()
        pinned: () => n.page === "search" ? [n.query] : []
        onUpdated: query => n.searchUpdated(query)
    }
    property PlaylistStore playlists: PlaylistStore {
        demo: n.demo
        onNotice: message => n.alert(message)
        onCreated: playlist => n.open(playlist)
        onRenamed: (key, title) => n.retitle(key, title)
        onRemoved: key => n.forget(key)
        onEdited: n.refresh()
    }
    property var detail: ({})
    signal navigated()
    // Something should play, but there is nowhere to play it yet. `start` plays it on the output that
    // the user chooses.
    signal outputWanted(var start)
    // The requested page is already open.
    signal stayed()
    signal restoreView(var position)
    property var captureView: () => null
    property var resumeView: null
    readonly property bool paginated: ["artists", "albums", "tracks", "playlists"].includes(page)
    // Track whose albums were requested. The source may search its services for them, so a
    // library change does not ask again.
    property string albumsKey: ""
    // Apart from `loading`: the page is usable before its albums arrive.
    property int albumsTicket: -1
    // The newest release of the open artist, and the request for the artists close to them.
    property var release: ({})
    property string peersKey: ""
    property int peersTicket: -1
    property int generation: 0
    property int playlistsTicket: -1
    property bool dirty: false
    property bool appending: false
    property int targetCount: 0
    property var pendingRows: []
    property int ticket: -1
    property bool loading: false
    // The source did not answer the latest request of this page.
    property bool failed: false
    property bool more: false
    // How many items the open library section holds, or 0 while the source has not told.
    property int counted: 0
    property int countTicket: -1
    readonly property int total: counted || (paginated && !more && !loading ? catalog.count : 0)
    property bool panel: false
    // The right panel shows lyrics instead of the queue.
    property bool lyricsPanel: false
    readonly property var labels: ({
            home: "Accueil",
            albums: "Albums",
            singles: qsTr("Singles and EPs"),
            compilations: qsTr("Compilations"),
            artists: "Artistes",
            tracks: "Morceaux",
            playlists: "Playlists",
            search: "Recherche",
            settings: "Réglages",
            detail: detail.title || "",
            track: detail.title || ""
        })
    signal alert(string msg)
    function snapshot() {
        return {
            page,
            detail,
            query,
            category,
            position: captureView()
        };
    }
    function visit(p, item = {}, q = "") {
        navigate({page: p, detail: Object.assign({}, item), query: q});
    }
    function navigate(s) {
        if (s.page === page && s.detail.key === detail.key && (s.detail.part || "") === part && s.query === query
                && (page !== "search" || (s.category || "all") === category)) {
            stayed();
            return;
        }
        history = history.concat([snapshot()]).slice(-25);
        future = [];
        load(s);
    }
    function submitSearch(text) {
        const q = text.trim();
        if (!canSearch || !q)
            return;
        // Submitting the displayed query again retries it after a failure.
        if (page === "search" && q === query)
            searches.request(q);
        navigate({page: "search", detail: {}, query: q, category: "all"});
    }
    function showCategory(kind) {
        if (page === "search")
            navigate({page, detail: {}, query, category: kind});
    }
    function searchUpdated(changed) {
        if (page !== "search" || changed !== query || searches.lookup(query).status === "queued")
            return;
        publishSearch();
        if (!loading) {
            restorePosition();
            if (dirty)
                Qt.callLater(updateLibrary);
        }
    }
    function publishSearch() {
        const entry = searches.lookup(query);
        loading = entry.status === "loading" || entry.status === "queued";
        searchFailed = entry.status === "failed";
        if (committedRows !== entry.rows)
            committedRows = entry.rows;
        catalog.replace(category === "all" ? entry.rows : Search.ofKind(entry.rows, category));
    }
    function back(forward) {
        const stack = forward ? future : history;
        if (!stack.length)
            return;
        if (forward) {
            history = history.concat([snapshot()]);
            future = stack.slice(0, -1);
        } else {
            future = future.concat([snapshot()]);
            history = stack.slice(0, -1);
        }
        load(stack[stack.length - 1]);
    }
    function load(s) {
        searches.cancelDraft();
        ++generation;
        resumeView = s.position || null;
        // An artist and the pages of all their tracks or albums share the same lists.
        if (page === "detail" && s.page === "detail" && detail.kind === "artist" && s.detail.key === detail.key) {
            detail = s.detail;
            view = viewOfPage();
            navigated();
            if (!loading)
                restorePosition();
            return;
        }
        searchFailed = false;
        failed = false;
        more = false;
        for (const rail of [catalog, albumRail, singleRail, compilationRail, peerRail])
            rail.clear();
        release = {};
        peersKey = "";
        peersTicket = -1;
        albumsKey = "";
        albumsTicket = -1;
        counted = 0;
        countTicket = -1;
        detail = s.detail;
        query = s.query;
        if (s.page === "search")
            category = s.category || "all";
        page = s.page;
        view = viewOfPage();
        if (page === "search") {
            ticket = -1;
            pendingRows = [];
            appending = false;
            committedRows = [];
            // A request sent now already reflects a pending library change.
            if (dirty && !["ready", "loading"].includes(searches.lookup(query).status)) {
                dirty = false;
                refreshSidebar();
            }
            searches.request(query);
            publishSearch();
        } else {
            refresh();
        }
        navigated();
        // Only a view built by this navigation takes over the filter focus.
        focusedCategory = "";
        if (!loading)
            restorePosition();
    }
    function viewOfPage() {
        if (page === "detail")
            return releases[part] ? "grid" : detail.kind === "artist" && !part ? "artist" : "tracks";
        if (page === "search")
            return category === "all" ? "overview" : category === "track" ? "tracks" : "grid";
        return ["albums", "artists", "playlists"].includes(page) ? "grid" : page;
    }
    function restorePosition() {
        // Home keeps its shelves between visits. On a first visit, it waits for their listing.
        if (!resumeView || (page === "home" && home.loading && !home.count))
            return;
        const position = resumeView;
        const pageGeneration = generation;
        const previousPage = page;
        const pageKey = detail.key;
        const previousQuery = query;
        resumeView = null;
        Qt.callLater(() => {
            if (pageGeneration === generation && previousPage === page && pageKey === detail.key && previousQuery === query)
                restoreView(position);
        });
    }
    function refresh() {
        const background = dirty;
        dirty = false;
        failed = false;
        ticket = -1;
        pendingRows = [];
        appending = false;
        if (page !== "search")
            loading = false;
        if (page === "home" || (background && page !== "playlists"))
            refreshSidebar();
        if (page === "search") {
            if (canSearch && query)
                searches.request(query, true);
            return;
        }
        if (page === "track") {
            // The page starts from the row that opened it and completes it from the source.
            if (demo) {
                publish(Demo.albumsOf(detail));
                return;
            }
            player.resolveMedia(detail.key, true);
            if (canBrowse && albumsKey !== detail.key) {
                albumsKey = detail.key;
                albumsTicket = player.ticket();
                player.browse(albumsTicket, Source.Detail, "", detail.key, 0);
            }
            return;
        }
        if (page === "settings" || !(page === "home" ? canHome : canBrowse))
            return;
        if (demo) {
            sidebarPlaylists.replace(playlists.demoPlaylists);
            if (page === "detail") {
                publish(detail.kind === "playlist" ? playlists.tracks(detail) : Demo.detail(detail));
                if (detail.kind === "artist")
                    peerRail.replace(Demo.similar(detail));
            }
            else if (paginated)
                catalog.replace(page === "playlists" ? playlists.demoPlaylists : Demo.list(page));
            else if (page === "home")
                home.preview(Demo.home(playlists.demoPlaylists));
            return;
        }
        if (page === "home") {
            // Shelves already shown stay in place while the home page refreshes.
            home.refresh();
            return;
        }
        // The rights and the name of a playlist may have changed with its tracks.
        if (page === "detail" && detail.kind === "playlist" && playlists.available)
            player.resolveMedia(detail.key, true);
        loading = true;
        targetCount = paginated ? Math.max(catalog.count, resumeView?.count || 0) : 0;
        if (page === "playlists")
            playlistsTicket = -1;
        requestPage(0);
        if (page === "detail" && detail.kind === "artist" && peersKey !== detail.key) {
            peersKey = detail.key;
            peersTicket = player.ticket();
            player.similar(peersTicket, detail.key);
        }
        if (paginated) {
            countTicket = player.ticket();
            player.count(countTicket, sections[page]);
        }
    }
    function refreshSidebar() {
        if (demo || !canBrowse)
            return;
        playlistsTicket = player.ticket();
        player.browse(playlistsTicket, Source.Playlists, "", "", 0);
    }
    function requestPage(offset) {
        ticket = player.ticket();
        player.browse(ticket, sections[page], query, detail.key || "", offset);
    }
    // The next rows of a list. After a failure, they come when the user asks again, not by scrolling.
    function fetch() {
        if (loading || !paginated || !more || failed)
            return;
        loading = true;
        appending = true;
        requestPage(catalog.count);
    }
    // Asks again for what did not come: the next rows of a list, or the whole page.
    function retry() {
        if (appending && more && catalog.count) {
            failed = false;
            fetch();
        } else {
            refresh();
        }
    }
    function publish(items) {
        if (page === "track") {
            albumRail.replace(items.filter(item => item.kind === "album"));
            return;
        }
        if (page === "detail" && detail.kind === "artist") {
            const found = Artist.arrange(items);
            release = found.latest;
            catalog.replace(found.tracks);
            for (const shelf in releases)
                releases[shelf].replace(found[shelf]);
            return;
        }
        catalog.replace(items);
    }
    function finish() {
        ticket = -1;
        pendingRows = [];
        loading = false;
        restorePosition();
        if (dirty)
            Qt.callLater(updateLibrary);
    }
    function updateLibrary() {
        if (dirty && !loading)
            refresh();
    }
    function retitle(key, title) {
        const patch = item => item.key === key ? Object.assign({}, item, {title}) : item;
        history = history.map(view => Object.assign({}, view, {detail: patch(view.detail)}));
        future = future.map(view => Object.assign({}, view, {detail: patch(view.detail)}));
        detail = patch(detail);
    }
    // Leaves a deleted playlist, and never comes back to it.
    function forget(key) {
        history = history.filter(view => view.detail.key !== key);
        future = future.filter(view => view.detail.key !== key);
        if (detail.key !== key || page !== "detail")
            return;
        if (history.length) {
            const view = history[history.length - 1];
            history = history.slice(0, -1);
            load(view);
        } else {
            load({page: "playlists", detail: {}, query: ""});
        }
    }
    // What is known about the open album, artist or playlist. A link starts with little more than a
    // name, and the source completes it.
    function detailHeader() {
        const fields = ({artist: ["wideArt", "biography", "genres", "formed", "born"], playlist: [],
            album: ["artist", "artists", "year", "releaseDate", "albumType", "version"]})[detail.kind];
        if (!fields || !detail.key)
            return detail;
        player.detailsRevision;
        const profile = demo ? Demo.profile(detail) : player.resolvedMedia(detail.key);
        const header = Object.assign({}, detail);
        for (const field of ["title", "art"].concat(fields)) {
            const known = profile[field];
            if (known?.length ?? known)
                header[field] = known;
        }
        return header;
    }
    // The picture that colours the page of an album, an artist or a playlist.
    readonly property string backdrop: {
        if (page !== "detail")
            return "";
        const header = detailHeader();
        return header.wideArt || header.art || release.art || "";
    }
    function withMediaDetails(item) {
        if (item.kind !== "track" || !item.key)
            return item;
        const needsArtists = !item.artists?.length || item.artists.some(artist => !artist.key);
        const needsAlbum = !item.album?.key;
        if (!needsArtists && !needsAlbum)
            return item;
        player.detailsRevision;
        const extra = player.resolvedMedia(item.key);
        return Object.assign({}, item, {
            artists: needsArtists && extra.artists?.some(artist => artist.key) ? extra.artists : item.artists,
            album: needsAlbum && extra.album?.key ? extra.album : item.album
        });
    }
    function resolveMediaDetails(item) {
        if (demo || !item.key)
            return;
        if (item.kind === "playlist" && playlists.available && !playlists.rights(item.key).known) {
            player.resolveMedia(item.key, true);
            return;
        }
        const details = withMediaDetails(item);
        const needsRelationships = details.kind === "track" && !player.resolvedMedia(item.key).key
            && (!details.album?.key || !details.artists?.length
                || details.artists.some(artist => !artist.key));
        const needsFavorite = hasFavorites && preference(item, false) === undefined;
        const needsDislike = player.supports(Source.NegativePreference)
            && preference(item, true) === undefined;
        if (needsRelationships || needsFavorite || needsDislike)
            player.resolveMedia(item.key, needsRelationships);
    }
    function preference(item, negative) {
        if (!item.key)
            return undefined;
        if (demo)
            return negative ? undefined : !!demoPlayer.favorites[item.key];
        player.mediaRevision;
        const state = player.preference(item.key, negative);
        const snapshot = negative ? item.disliked : item.favorite;
        return typeof state === "boolean" ? state : typeof snapshot === "boolean" ? snapshot : undefined;
    }
    function canSetPreference(item, negative) {
        player.mediaRevision;
        if (item.kind === "station")
            return false;
        return !!item.key && (demo ? !negative : online && player.canSetPreference(item.key, negative));
    }
    function setPreference(item, negative, value) {
        if (!canSetPreference(item, negative))
            return;
        if (demo)
            demoPlayer.favorites = Object.assign({}, demoPlayer.favorites, {[item.key]: value});
        else
            player.setPreference(item.key, negative, value);
    }
    function enqueue(item, next = false) {
        if (!canQueueItem(item))
            return;
        if (demo)
            demoPlayer.add(demoSongs(item), next);
        else
            player.enqueue(item.key, next);
    }
    function playQueued(item) {
        if (item.playable === false)
            return;
        if (demo)
            demoPlayer.jump(item.id);
        else
            player.playQueued(item.output || "", item.queue || "", item.id || "", item.index);
    }
    // Albums, artists and playlists open their details unless the source says otherwise.
    function browsable(item) {
        return canBrowse && item.browsable !== false && ["artist", "album", "playlist"].includes(item.kind);
    }
    // A station builds its track list while it plays, so it is only started, never queued.
    function canQueueItem(item) {
        return canEnqueue && item.playable !== false && item.kind !== "station";
    }
    function canOpen(item) {
        return !!item.key && (browsable(item) || (canPlay && item.playable !== false));
    }
    // The album of a song has the picture of the song until the source sends its own.
    function openLink(link, song) {
        open(link.kind === "album" && song?.art ? Object.assign({}, link, {art: song.art}) : link);
    }
    // Shows an album, an artist or a playlist. A song plays, or pauses if it plays already. See `play`
    // for its place.
    function open(item, place = null) {
        if (!item.key)
            return;
        if (item.kind !== "track" && browsable(item))
            visit("detail", item);
        else
            toggle(item, place);
    }
    readonly property bool canShowTrack: online
    function showTrack(item) {
        if (!canShowTrack || !item.key || item.kind !== "track")
            return;
        // The page shows the media, not a queue entry that may move or be removed.
        const media = Object.assign({}, item);
        for (const field of ["id", "queue", "output", "index", "place", "playlist", "entry"])
            delete media[field];
        visit("track", media);
    }
    function share(link) {
        systemApp.copyText(link);
        alert(qsTr("Link copied"));
    }
    function toggle(item, place = null) {
        if (isCurrent(item))
            cmd(Source.Toggle);
        else
            play(item, false, place);
    }
    // Starts something from its beginning. The place of a song says what follows it: `{page: true}` is
    // the rest of the open album or playlist, `{list, row}` the rest of a list. Without one, it is alone.
    function play(item, shuffle = false, place = null) {
        if (!canPlay || (shuffle && !canShuffle) || item.playable === false) return;
        if (demo) {
            playDemo(item, place);
            return;
        }
        if (canOutput && !player.state.id && !player.state.waiting) {
            outputWanted(() => play(item, shuffle, place));
            return;
        }
        if (item.kind === "track" && place?.page)
            player.play(detail.key, item.key, shuffle);
        else if (item.kind === "track" && place?.list)
            player.playSongs(following(item, place).map(song => song.key));
        else
            player.play(item.key, "", shuffle);
    }
    // The songs of a list from one of them on. A library has far more of them than a queue needs.
    function following(item, place) {
        const first = rowOf(item, place);
        if (first < 0)
            return [item];
        const songs = [];
        for (let row = first; row < place.list.count && songs.length < 100; ++row) {
            const song = place.list.at(row);
            if (song.kind === "track" && song.key && song.playable !== false)
                songs.push(song);
        }
        return songs;
    }
    // The list may have changed since the user saw this song, under an open menu for example.
    function rowOf(item, place) {
        if (place.list.at(place.row).key === item.key)
            return place.row;
        for (let row = 0; row < place.list.count; ++row) {
            if (place.list.at(row).key === item.key)
                return row;
        }
        return -1;
    }
    function demoSongs(item) {
        return item.kind === "track" ? [item] : item.kind === "playlist" ? playlists.tracks(item)
            : Demo.detail(item).filter(song => song.kind === "track");
    }
    function playDemo(item, place) {
        const song = item.kind === "track";
        const source = !song ? item : place?.page ? detail : {};
        const songs = song && place?.list ? following(item, place) : demoSongs(source.key ? source : item);
        const from = song ? Math.max(0, songs.findIndex(row => row.key === item.key)) : 0;
        demoPlayer.start(songs.slice(from), source, source.kind === "playlist" ? from + 1 : 0);
    }
    function cmd(name, value = 0) {
        if (!demo) {
            const first = home.first("track");
            if (name === Source.Toggle && !player.state.pending && !now.title && first.key) {
                play(first);
                return;
            }
            player.control(name, value);
            return;
        }
        if (name === Source.Toggle)
            demoPlayer.paused = !demoPlayer.paused;
        else if (name === Source.Volume)
            demoPlayer.volume = value;
        else if (name === Source.Next || name === Source.Previous)
            demoPlayer.step(name === Source.Next ? 1 : -1);
        else
            alert("Simulation · aucune lecture audio");
    }
    function showQueue() {
        if (!canQueue) return;
        panel = !panel || lyricsPanel;
        lyricsPanel = false;
    }
    function showLyrics() {
        if (!canLyrics) return;
        panel = !panel || !lyricsPanel;
        lyricsPanel = true;
    }
    // Demo mode has no provider, so it previews synthetic lyrics at the demo position.
    function previewLyrics() {
        if (demo)
            lyrics.preview(now.key, Demo.lyrics(now), now.duration, 62);
    }
    // Demo analysis is generated, so it is labelled as synthetic wherever it appears.
    function previewAnalysis() {
        if (!demo)
            return;
        const sample = Demo.analysis(now);
        analysis.preview(now.key, sample.energy, now.duration, sample.bpm, sample.key,
                         qsTr("Synthetic demo analysis"));
    }
    onNowChanged: {
        previewLyrics();
        previewAnalysis();
    }
    property Connections backend: Connections {
        target: player
        function onResults(id, data, canContinue) {
            if (n.searches.receive(id, data, canContinue))
                return;
            if (id === n.playlistsTicket) {
                n.playlistsTicket = -1;
                sidebarPlaylists.replace(data);
            } else if (id === n.albumsTicket) {
                n.albumsTicket = -1;
                n.publish(data);
            } else if (id === n.ticket && n.page === "detail") {
                n.publish(data);
                // A slower service completes the page later, under the same ticket.
                if (!canContinue)
                    n.finish();
            } else if (id === n.ticket) {
                if (n.appending) {
                    catalog.append(data);
                } else {
                    // A refresh spans every loaded page. Publish only the complete snapshot.
                    if (n.page === "playlists" && !n.pendingRows.length)
                        sidebarPlaylists.replace(data);
                    for (const row of data)
                        n.pendingRows.push(row);
                    if (canContinue && data.length && n.pendingRows.length < n.targetCount) {
                        n.requestPage(n.pendingRows.length);
                        return;
                    }
                    n.publish(n.pendingRows);
                }
                n.more = n.paginated && canContinue && data.length > 0;
                n.finish();
            }
        }
        function onSimilarFound(id, artists) {
            if (id === n.peersTicket)
                peerRail.replace(artists.filter(artist => artist.key !== n.detail.key));
        }
        function onCounted(id, total) {
            if (id === n.countTicket)
                n.counted = total;
        }
        function onBrowseFailed(id) {
            if (n.searches.fail(id))
                return;
            if (id === n.ticket) {
                n.failed = true;
                n.finish();
            }
        }
        function onLibraryChanged() {
            n.searches.invalidate(n.page === "search" ? [n.query] : []);
            n.dirty = true;
            Qt.callLater(n.updateLibrary);
        }
        function onWarning(message) {
            n.alert(message);
        }
    }
    property Connections session: Connections {
        target: sourceSession
        property bool wasConnected: false
        function onChanged() {
            if (wasConnected === sourceSession.connected || n.demo)
                return;
            wasConnected = sourceSession.connected;
            if (!wasConnected) {
                n.panel = false;
                n.playlistsTicket = -1;
                sidebarPlaylists.clear();
                n.history = [];
                n.future = [];
                n.searches.invalidate();
                n.load({page: "settings", detail: {}, query: ""});
            } else {
                n.load({
                    page: player.supports(Source.Catalog) || player.supports(Source.Discovery)
                        ? "home" : "settings",
                    detail: {},
                    query: ""
                });
            }
        }
    }
    property Connections shelves: Connections {
        target: home
        function onStatusChanged() {
            if (!home.loading && n.page === "home")
                n.restorePosition();
        }
    }
    property Connections appearance: Connections {
        target: systemApp
        function onThemeDiagnosticsChanged() {
            // The tab that explains the problem does not need to be named.
            if (systemApp.themeDiagnostics.length && (n.page !== "settings" || setup.tab !== "look"))
                n.alert(qsTr("Vérifiez le thème dans Réglages → Apparence."));
        }
    }
    Component.onCompleted: {
        previewLyrics();
        previewAnalysis();
        session.wasConnected = sourceSession.connected;
        refresh();
    }
}
