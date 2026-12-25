import Sillage 1.0
import QtQuick
import "Artist.js" as Artist
import "Demo.js" as Demo
import "Search.js" as Search

PlayerCommands {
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
    playlists: PlaylistStore {
        demo: n.demo
        onNotice: message => n.alert(message)
        onCreated: playlist => n.open(playlist)
        onRenamed: (key, title) => n.retitle(key, title)
        onRemoved: key => n.forget(key)
        onEdited: n.refresh()
    }
    list: OpenList {
        demo: n.demo
        page: n.page
        part: n.part
        detail: n.detail
        paged: n.paginated
        section: n.sections[n.page] ?? Source.Tracks
        rows: n.releases[n.part] || catalog
        settled: !n.loading || n.appending
        more: n.more
        capture: () => n.captureView()
        onWanted: n.relist()
        onWidened: behind => n.relax(behind)
    }
    property SongPicks picks: SongPicks {}
    signal navigated()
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
    readonly property int total: counted || (paginated && !list.query && !more && !loading ? catalog.total : 0)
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
    function snapshot() {
        return {
            page,
            detail,
            query,
            category,
            list: list.state(),
            position: captureView()
        };
    }
    function visit(p, item = {}, q = "") {
        navigate({page: p, detail: Object.assign({}, item), query: q});
    }
    function navigate(s) {
        if (s.page === page && s.detail.key === detail.key && (s.detail.part || "") === part && s.query === query
                && (page !== "search" || (s.category || "all") === category)) {
            list.close();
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
        selection.clear();
        searches.cancelDraft();
        list.leave();
        ++generation;
        resumeView = s.position || null;
        // An artist and the pages of all their tracks or albums share the same lists.
        if (page === "detail" && s.page === "detail" && detail.kind === "artist" && s.detail.key === detail.key) {
            detail = s.detail;
            list.start(s.list);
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
        list.start(s.list);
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
        list.outdate();
        if (page === "home" || (background && (page !== "playlists" || list.query)))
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
        if (page === "playlists" && !list.query)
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
        if (paginated)
            player.browse(ticket, sections[page], list.query, "", offset, list.order, list.reversed);
        else
            player.browse(ticket, sections[page], query, detail.key || "", offset);
    }
    // The open library from its first page on, in another order or with another search.
    function relist() {
        selection.clear();
        failed = false;
        appending = false;
        pendingRows = [];
        targetCount = 0;
        loading = true;
        requestPage(0);
    }
    // The search of the open list ended. The page goes back to where it was before.
    function relax(behind) {
        const top = {offset: 0, header: 0, index: -1, count: 0};
        if (list.library) {
            selection.clear();
            ticket = -1;
            pendingRows = [];
            appending = false;
            loading = false;
            failed = false;
            more = behind?.more ?? false;
            if (!behind?.whole) {
                resumeView = behind?.position ?? top;
                if (behind?.position)
                    refresh();
                else
                    relist();
                return;
            }
        }
        restoreView(behind?.position ?? top);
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
        if (page === "detail")
            list.compare();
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
    // Albums, artists and playlists open their details unless the source says otherwise.
    function browsable(item) {
        return canBrowse && item.browsable !== false && ["artist", "album", "playlist"].includes(item.kind);
    }
    function canOpen(item) {
        return !!item.key && (browsable(item) || (canPlay && item.playable !== false));
    }
    // The album of a song has the picture of the song until the source sends its own.
    function pictured(link, song) {
        return link.kind === "album" && song?.art ? Object.assign({}, link, {art: song.art}) : link;
    }
    function openLink(link, song) {
        open(pictured(link, song));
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
    // The page of what the music comes from, with its songs: a playlist, an album, or all tracks of an
    // artist. Nothing when the source does not tell.
    readonly property var originPage: !origin.key || !browsable(origin) ? null
        : origin.kind === "artist" ? Object.assign({}, origin, {part: "tracks"}) : origin
    readonly property var albumPage: {
        const song = withMediaDetails(now);
        return song.album?.key ? pictured(song.album, song) : null;
    }
    readonly property bool canShowPlaying: canBrowse && !!now.key && now.kind === "track"
        && !!(originPage || albumPage)
    function isOpen(place, keys) {
        return page === "detail" && part === (place.part || "") && keys.includes(detail.key);
    }
    // Where the song in the player is among others: `here` when the open list has it, else the page to
    // open. The album of the song stands in for a source that does not tell, and for a list that the
    // song has left.
    function placeOfPlaying() {
        const listed = catalog.holds(songKeys);
        if (originPage && !isOpen(originPage, originKeys))
            return {page: originPage};
        if (originPage ? listed || loading : listed && view === "tracks" && page !== "search")
            return {here: true, page: originPage};
        // The page of an artist only shows a few of their songs.
        if (listed && view === "artist")
            return {page: Object.assign({}, detail, {part: "tracks"})};
        return albumPage && !isOpen(albumPage, [albumPage.key]) ? {page: albumPage} : {};
    }
    function showPlaying() {
        const place = placeOfPlaying();
        if (place.here)
            reveal();
        else if (place.page)
            navigate({page: "detail", detail: place.page, query: "", position: {playing: true}});
        else
            stayed();
    }
    // The open list brings the song to the middle of the page, out of a search that does not show it.
    function reveal() {
        const shown = () => catalog.locate(songKeys, originPlace) >= 0;
        if (!shown())
            list.close();
        stayed();
        const here = shown();
        // The page also goes to the song when what it still waits for has come.
        if (!here || resumeView)
            resumeView = Object.assign({}, resumeView, {playing: true});
        if (here)
            restoreView({playing: true, near: true});
    }
    function share(link) {
        systemApp.copyText(link);
        alert(qsTr("Link copied"));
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
            if (n.searches.receive(id, data, canContinue) || n.list.adopt(id, data, canContinue))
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
                    n.list.extend(data);
                } else {
                    // A refresh spans every loaded page. Publish only the complete snapshot.
                    if (n.page === "playlists" && !n.list.query && !n.pendingRows.length)
                        sidebarPlaylists.replace(data);
                    for (const row of data)
                        n.pendingRows.push(row);
                    if (canContinue && data.length && n.pendingRows.length < n.targetCount) {
                        n.requestPage(n.pendingRows.length);
                        return;
                    }
                    n.list.receive(n.pendingRows);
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
                if (n.paginated && !n.appending)
                    n.list.refuse();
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
