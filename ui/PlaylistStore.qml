import QtQuick
import "Demo.js" as Demo

// Playlist rights and edits for the interface. Demo mode keeps its own playlists in memory, since
// it has no source to edit.
QtObject {
    id: store
    property bool demo: false
    readonly property bool available: demo || playlistEditor.available
    readonly property bool canCreate: {
        playlistEditor.revision;
        return demo || playlistEditor.canCreate();
    }
    readonly property bool listing: !demo && playlistEditor.listing
    readonly property bool listingFailed: !demo && playlistEditor.listingFailed
    // Playlists that accept tracks.
    readonly property var choices: demo ? demoPlaylists.filter(item => rights(item.key).tracks) : playlistEditor.choices
    readonly property var none: ({known: false, tracks: false, rename: false, erase: false})

    property var demoPlaylists: Demo.list("playlists")
    property var demoTracks: ({})
    property int demoSerial: 0
    // One demo playlist stays read-only, as in a real library.
    readonly property string demoReadOnly: demoPlaylists.length > 2 ? "playlist2" : ""

    signal notice(string message)
    signal created(var playlist)
    signal renamed(string key, string title)
    signal removed(string key)
    signal dismissed()
    // Demo playlists changed.
    signal edited()

    function rights(key) {
        playlistEditor.revision;
        if (!demo)
            return playlistEditor.rights(key || "");
        if (!demoPlaylists.some(item => item.key === key))
            return none;
        const open = key !== demoReadOnly;
        return {known: true, tracks: open, rename: open, erase: open};
    }
    // An album stands for its tracks where the source takes it.
    function canAdd(item) {
        playlistEditor.revision;
        return !!item.key && (demo ? ["track", "album"].includes(item.kind) : playlistEditor.accepts(item.kind || ""));
    }
    function canRemove(item) {
        playlistEditor.revision;
        if (!item.playlist || !item.entry)
            return false;
        return demo ? rights(item.playlist).tracks : playlistEditor.canRemove(item.playlist, item.entry, item.key);
    }
    function list() {
        if (!demo)
            playlistEditor.list();
    }
    function create(name, items = []) {
        if (!demo) {
            playlistEditor.create(name, items.map(item => item.key));
            return;
        }
        const playlist = Object.assign(Demo.make("playlist", 5 + demoSerial), {key: "playlist-new-" + demoSerial++, title: name, art: ""});
        demoPlaylists = [playlist].concat(demoPlaylists);
        keep(playlist.key, []);
        if (items.length) {
            add(playlist, items);
            return;
        }
        edited();
        created(playlist);
    }
    function rename(item, name) {
        if (!demo) {
            playlistEditor.rename(item.key, name);
            return;
        }
        demoPlaylists = demoPlaylists.map(row => row.key === item.key ? Object.assign({}, row, {title: name}) : row);
        edited();
        renamed(item.key, name);
    }
    function add(playlist, items) {
        if (!demo) {
            playlistEditor.add(playlist.key, playlist.title, items.map(item => item.key));
            return;
        }
        const held = tracks(playlist);
        const news = items.reduce((all, item) => all.concat(item.kind === "album" ? Demo.detail(item) : [item]), [])
            .filter(item => !held.some(row => row.key === item.key));
        keep(playlist.key, held.concat(news));
        edited();
        notice((!news.length ? qsTr("Already in “%1”") : items.length === 1 ? qsTr("Added to “%1”")
            : news.length < items.length ? qsTr("%1 of %2 tracks added to “%3”").arg(news.length).arg(items.length)
            : qsTr("%1 tracks added to “%2”").arg(news.length)).arg(playlist.title));
    }
    // The same with the songs picked in the list. A source only needs their keys.
    function addPicked(playlist) {
        if (demo)
            add(playlist, selection.songs());
        else
            playlistEditor.add(playlist.key, playlist.title, selection.keys());
    }
    function createPicked(name) {
        if (demo)
            create(name, selection.songs());
        else
            playlistEditor.create(name, selection.keys());
    }
    // Rows of one playlist. All of them leave it, or none.
    function remove(items) {
        if (!items.length || !items.every(canRemove))
            return;
        const key = items[0].playlist, entries = items.map(item => item.entry);
        if (!demo) {
            playlistEditor.remove(key, entries, items.map(item => item.key));
            return;
        }
        keep(key, tracks({key, kind: "playlist"}).filter(row => !entries.includes(row.entry)));
        edited();
        notice(items.length === 1 ? qsTr("Removed from the playlist")
            : qsTr("%1 tracks removed from the playlist").arg(items.length));
    }
    function erase(item) {
        if (!demo) {
            playlistEditor.erase(item.key, item.title);
            return;
        }
        demoPlaylists = demoPlaylists.filter(row => row.key !== item.key);
        edited();
        removed(item.key);
        notice(qsTr("“%1” was deleted").arg(item.title));
    }
    // Rows of a demo playlist, each with its place.
    function tracks(playlist) {
        return demoTracks[playlist.key] ?? numbered(playlist.key, Demo.detail(playlist));
    }
    function numbered(key, rows) {
        return rows.map((row, index) => Object.assign({}, row,
            {playlist: key, entry: String(index + 1), number: index + 1}));
    }
    function keep(key, rows) {
        demoTracks = Object.assign({}, demoTracks, {[key]: numbered(key, rows)});
    }

    property Connections backend: Connections {
        target: playlistEditor
        function onNotice(message) {
            store.notice(message);
        }
        function onCreated(playlist) {
            store.created(playlist);
        }
        function onRenamed(key, title) {
            store.renamed(key, title);
        }
        function onRemoved(key) {
            store.removed(key);
        }
        function onDismissed() {
            store.dismissed();
        }
    }
}
