import Sillage 1.0
import QtQuick
import "Demo.js" as Demo

QtObject {
    id: n
    objectName: "navigation"
    property bool demo: demoMode
    readonly property bool online: demo || sourceSession.connected
    readonly property bool canBrowse: online && player.supports(Source.Catalog)
    readonly property bool canSearch: online && player.supports(Source.Searchable)
    readonly property bool canPlay: online && player.supports(Source.Playback)
    readonly property bool hasFavorites: demo || player.supports(Source.Favorites)
    readonly property bool canQueue: canPlay && player.supports(Source.Queue)
    readonly property bool canEnqueue: {
        player.mediaRevision;
        player.state.id;
        return canQueue && (demo || player.canEnqueue());
    }
    readonly property bool canLocal: online && player.supports(Source.LocalAudio)
    readonly property bool canOutput: canLocal || (online && player.supports(Source.Outputs))
    readonly property bool canShuffle: canPlay && player.supports(Source.Shuffling)
    readonly property var sections: ({home: Source.Albums, albums: Source.Albums, artists: Source.Artists,
        tracks: Source.Tracks, playlists: Source.Playlists, search: Source.Search, detail: Source.Detail})

    property string page: canBrowse ? "home" : "settings"
    property var history: []
    property var future: []
    property string query: ""
    property string searchResultsQuery: ""
    property bool searchFailed: false
    property Timer searchDelay: Timer {
        interval: 300
        onTriggered: n.refresh()
    }
    property var detail: ({})
    signal navigated()
    signal restoreView(var position)
    property var captureView: () => null
    property var resumeView: null
    readonly property bool paginated: ["artists", "albums", "tracks", "playlists"].includes(page)
    property int serial: 0
    property int tracksTicket: -1
    property int playlistsTicket: -1
    property bool dirty: false
    property bool appending: false
    property int targetCount: 0
    property var pendingRows: []
    property int ticket: -1
    property bool loading: false
    property bool more: false
    property bool panel: false
    property bool outputs: false
    property var sample: Demo.make("track", 0)
    property bool paused: true
    property int volume: 65
    property var now: demo ? sample : player.state.current
    property bool playing: demo ? !paused : player.state.playing
    property var demoQueue: Demo.list("tracks").slice(1).map((item, index) =>
        Object.assign(item, {id: "demo-entry-" + index, removable: true}))
    property var demoFavorites: ({})
    property var next: demo ? demoQueue : player.queue
    readonly property var labels: ({
            home: "Accueil",
            albums: "Albums",
            artists: "Artistes",
            tracks: "Morceaux",
            playlists: "Playlists",
            search: "Recherche",
            settings: "Réglages",
            detail: detail.title || ""
        })
    signal alert(string msg)
    function snapshot() {
        return {
            page,
            detail,
            query,
            position: captureView()
        };
    }
    function visit(p, item = {}, q = "") {
        navigate({page: p, detail: Object.assign({}, item), query: q});
    }
    function navigate(s) {
        if (s.page === page && s.detail.key === detail.key && s.query === query)
            return;
        history = history.concat([snapshot()]).slice(-25);
        future = [];
        load(s);
    }
    function editSearch(text, immediate) {
        if (!canSearch)
            return;
        const q = text.trim();
        if (page !== "search") {
            if (q)
                navigate({page: "search", detail: {}, query: q, debounce: !immediate});
            return;
        }
        if (q === query) {
            if (immediate && (searchDelay.running || searchFailed)) {
                searchDelay.stop();
                refresh();
            }
            return;
        }
        query = q;
        scheduleSearch(!immediate);
    }
    function scheduleSearch(debounce) {
        // Invalidate the previous request as soon as the field is edited.
        searchDelay.stop();
        ticket = -1;
        searchFailed = false;
        if (!query) {
            loading = false;
            searchResultsQuery = "";
            catalog.clear();
        } else if (debounce) {
            loading = true;
            searchDelay.restart();
        } else {
            refresh();
        }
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
        searchDelay.stop();
        searchResultsQuery = "";
        searchFailed = false;
        more = false;
        resumeView = s.position || null;
        catalog.clear();
        albumRail.clear();
        detail = s.detail;
        query = s.query;
        page = s.page;
        if (page === "search")
            scheduleSearch(s.debounce);
        else
            refresh();
        navigated();
        if (!loading)
            restorePosition();
    }
    function restorePosition() {
        if (!resumeView || (page === "home" && tracksTicket >= 0))
            return;
        const position = resumeView;
        const pageTicket = serial;
        const previousPage = page;
        const pageKey = detail.key;
        const previousQuery = query;
        resumeView = null;
        Qt.callLater(() => {
            if (pageTicket === serial && previousPage === page && pageKey === detail.key && previousQuery === query)
                restoreView(position);
        });
    }
    function refresh() {
        if (searchDelay.running)
            return;
        const background = dirty;
        dirty = false;
        ticket = tracksTicket = -1;
        pendingRows = [];
        appending = false;
        loading = false;
        if (!demo && canBrowse && (page === "home" || (background && page !== "playlists"))) {
            playlistsTicket = ++serial;
            player.browse(playlistsTicket, Source.Playlists, "", "", 0);
        }
        if (page === "settings" || (page === "search" ? !canSearch || !query : !canBrowse))
            return;
        searchFailed = false;
        if (demo) {
            sidebarPlaylists.replace(Demo.list("playlists"));
            homeTracks.replace(Demo.list("tracks"));
            if (page === "detail")
                publish(Demo.detail(detail));
            else if (page === "search")
                publish(Demo.list("albums").concat(Demo.list("tracks"), Demo.list("artists"), Demo.list("playlists")).filter(t => t.title.toLowerCase().includes(query.toLowerCase())));
            else if (paginated)
                catalog.replace(Demo.list(page));
            else
                publish(Demo.list("albums"));
            return;
        }
        loading = true;
        targetCount = paginated ? Math.max(catalog.count, resumeView?.count || 0) : 0;
        if (page === "home") {
            tracksTicket = ++serial;
            player.browse(tracksTicket, Source.Tracks, "", "", 0);
        }
        if (page === "playlists")
            playlistsTicket = -1;
        requestPage(0);
    }
    function requestPage(offset) {
        ticket = ++serial;
        player.browse(ticket, sections[page], query, detail.key || "", offset);
    }
    function fetch() {
        if (loading || !paginated || !more)
            return;
        loading = true;
        appending = true;
        requestPage(catalog.count);
    }
    function publish(items) {
        if (page === "detail" && detail.kind === "artist") {
            catalog.replace(items.filter(item => item.kind === "track"));
            albumRail.replace(items.filter(item => item.kind === "album"));
            return;
        }
        catalog.replace(items);
        if (page === "home")
            albumRail.replace(items.slice(1));
        else if (page === "search")
            searchResultsQuery = query;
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
    function detailHeader() {
        if (detail.kind !== "artist" || !detail.key)
            return detail;
        player.detailsRevision;
        const profile = player.resolvedMedia(detail.key);
        return Object.assign({}, detail, {
            title: profile.title || detail.title,
            art: profile.art || detail.art
        });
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
            return negative ? undefined : !!demoFavorites[item.key];
        player.mediaRevision;
        const state = player.preference(item.key, negative);
        const snapshot = negative ? item.disliked : item.favorite;
        return typeof state === "boolean" ? state : typeof snapshot === "boolean" ? snapshot : undefined;
    }
    function canSetPreference(item, negative) {
        player.mediaRevision;
        return !!item.key && (demo ? !negative : online && player.canSetPreference(item.key, negative));
    }
    function setPreference(item, negative, value) {
        if (!canSetPreference(item, negative))
            return;
        if (demo)
            demoFavorites = Object.assign({}, demoFavorites, {[item.key]: value});
        else
            player.setPreference(item.key, negative, value);
    }
    function canRemove(item) {
        player.mediaRevision;
        return !!item.id && (demo ? demoQueue.some(row => row.id === item.id)
                                 : online && player.canRemoveUpcoming(item.output || "", item.queue || "", item.id));
    }
    function removeUpcoming(item) {
        if (!canRemove(item))
            return;
        if (demo)
            demoQueue = demoQueue.filter(row => row.id !== item.id);
        else
            player.removeUpcoming(item.output, item.queue, item.id);
    }
    function enqueue(item, next = false) {
        if (!canEnqueue)
            return;
        if (demo)
            alert(qsTr("Demo queue"));
        else
            player.enqueue(item.key, next);
    }
    function playUpcoming(item) {
        if (item.playable === false)
            return;
        if (demo)
            play(item);
        else
            player.playUpcoming(item.output || "", item.queue || "", item.id || "", item.index);
    }
    function open(item) {
        if (!item.key)
            return;
        if (item.kind === "track")
            play(item);
        else if (canBrowse && ["artist", "album", "playlist"].includes(item.kind))
            visit("detail", item);
        else
            play(item);
    }
    function play(item, shuffle = false, inDetail = true) {
        if (!canPlay || (shuffle && !canShuffle)) return;
        if (demo) {
            sample = item.kind === "track" ? item : Demo.detail(item)[0];
            paused = false;
            return;
        }
        if (canOutput && !player.state.id && !player.state.waiting) {
            showPanel(true);
            return;
        }
        if (inDetail && page === "detail" && item.kind === "track" && detail.kind !== "artist")
            player.play(detail.key, item.key, shuffle);
        else
            player.play(item.key, "", shuffle);
    }
    function cmd(name, value = 0) {
        if (!demo) {
            if (name === Source.Toggle && !player.state.pending && !now.title && homeTracks.count) {
                play(homeTracks.first);
                return;
            }
            player.control(name, value);
            return;
        }
        if (name === Source.Toggle)
            paused = !paused;
        else if (name === Source.Volume)
            volume = value;
        else if (name === Source.Next || name === Source.Previous)
            sample = Demo.make("track", (parseInt(sample.key.slice(5)) + (name === Source.Next ? 1 : 11)) % 12);
        else
            alert("Simulation · aucune lecture audio");
    }
    function showPanel(devices) {
        if (devices ? !canOutput : !canQueue) return;
        panel = !panel || devices !== outputs;
        outputs = devices;
    }
    property Connections backend: Connections {
        target: player
        function onResults(id, data, canContinue) {
            if (id === n.tracksTicket) {
                n.tracksTicket = -1;
                homeTracks.replace(data);
                if (!n.loading)
                    n.restorePosition();
            } else if (id === n.playlistsTicket) {
                n.playlistsTicket = -1;
                sidebarPlaylists.replace(data);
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
        function onBrowseFailed(id) {
            if (id === n.tracksTicket) {
                n.tracksTicket = -1;
                if (!n.loading)
                    n.restorePosition();
            } else if (id === n.ticket) {
                if (n.page === "search")
                    n.searchFailed = true;
                n.finish();
            }
        }
        function onLibraryChanged() {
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
                homeTracks.clear();
                n.playlistsTicket = -1;
                sidebarPlaylists.clear();
                n.history = [];
                n.future = [];
                n.load({page: "settings", detail: {}, query: ""});
            } else {
                n.load({
                    page: player.supports(Source.Catalog) ? "home" : "settings",
                    detail: {},
                    query: ""
                });
            }
        }
    }
    property Connections appearance: Connections {
        target: systemApp
        function onThemeDiagnosticsChanged() {
            if (systemApp.themeDiagnostics.length && n.page !== "settings")
                n.alert(qsTr("Vérifiez le thème dans Réglages → Apparence."));
        }
    }
    Component.onCompleted: {
        session.wasConnected = sourceSession.connected;
        refresh();
    }
}
