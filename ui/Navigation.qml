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
    readonly property bool canQueue: canPlay && player.supports(Source.Queue)
    readonly property bool canLocal: online && player.supports(Source.LocalAudio)
    readonly property bool canOutput: canLocal || (online && player.supports(Source.Outputs))
    readonly property bool canShuffle: canPlay && player.supports(Source.Shuffling)
    readonly property var sections: ({home: Source.Albums, albums: Source.Albums, artists: Source.Artists,
        tracks: Source.Tracks, playlists: Source.Playlists, search: Source.Search, detail: Source.Detail})

    property string page: canBrowse ? "home" : "settings"
    property var history: []
    property var future: []
    property string query: ""
    property var detail: ({})
    property var rows: []
    readonly property bool paginated: ["artists", "albums", "tracks", "playlists"].includes(page)
    property var tracks: []
    property var playlists: []
    property int ticket: 0
    property bool loading: false
    property bool more: false
    property bool panel: false
    property bool outputs: false
    property var sample: Demo.make("track", 0)
    property bool paused: true
    property int volume: 65
    property var now: demo ? sample : player.state.current
    property bool playing: demo ? !paused : player.state.playing
    property var next: demo ? Demo.list("tracks").slice(1) : player.queue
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
            query
        };
    }
    function visit(p, item = {}, q = "") {
        if (p !== page || item.key !== detail.key || q !== query) {
            history = history.concat([snapshot()]).slice(-25);
            future = [];
        }
        load({
            page: p,
            detail: item,
            query: q
        });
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
        detail = s.detail;
        query = s.query;
        page = s.page;
        refresh();
    }
    function refresh() {
        ticket += 3;
        more = false;
        loading = false;
        catalog.clear();
        rows = [];
        if (page === "settings" || (page === "search" ? !canSearch : !canBrowse))
            return;
        if (demo) {
            playlists = Demo.list("playlists");
            tracks = Demo.list("tracks");
            if (page === "detail")
                rows = Demo.detail(detail);
            else if (page === "search")
                rows = Demo.list("albums").concat(tracks, Demo.list("artists"), playlists).filter(t => t.title.toLowerCase().includes(query.toLowerCase()));
            else if (paginated)
                catalog.append(Demo.list(page));
            else
                rows = Demo.list("albums");
            return;
        }
        if (page === "home") {
            player.browse(ticket + 1, Source.Tracks, "", "", 0);
            player.browse(ticket + 2, Source.Playlists, "", "", 0);
        }
        fetch();
    }
    function fetch() {
        loading = true;
        player.browse(ticket, sections[page], query, detail.key || "", paginated ? catalog.count : rows.length);
    }
    function open(item) {
        if (item.kind === "track" || !canBrowse)
            play(item);
        else
            visit("detail", item);
    }
    function play(item, shuffle = false) {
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
        if (page === "detail" && item.kind === "track" && detail.kind !== "artist")
            player.play(detail.key, item.key, shuffle);
        else
            player.play(item.key, "", shuffle);
    }
    function cmd(name, value = 0) {
        if (!demo) {
            if (name === Source.Toggle && !player.state.pending && !now.title && tracks.length) {
                play(tracks[0]);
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
            if (id === n.ticket) {
                if (n.paginated)
                    catalog.append(data);
                else
                    n.rows = Array.from(data);
                n.more = canContinue;
                n.loading = false;
            }
            if (id === n.ticket + 1)
                n.tracks = data;
            if (id === n.ticket + 2)
                n.playlists = data;
        }
        function onLibraryChanged() {
            if (!n.loading && n.page === "home")
                n.refresh();
        }
        function onWarning(message) {
            n.loading = false;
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
                n.tracks = [];
                n.playlists = [];
                n.history = [];
                n.future = [];
                n.detail = {};
                n.page = "settings";
                n.refresh();
            } else {
                n.load({
                    page: player.supports(Source.Catalog) ? "home" : "settings",
                    detail: {},
                    query: ""
                });
            }
        }
    }
    property Connections preferences: Connections {
        target: systemApp
        function onWarning(message) { n.alert(message); }
    }
    Component.onCompleted: {
        session.wasConnected = sourceSession.connected;
        refresh();
    }
}
