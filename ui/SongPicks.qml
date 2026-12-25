import QtQuick

// The songs that the user picked in the open list, and what becomes of all of them at once. A library
// comes in pages, so when every song is picked the list loads the other ones first.
QtObject {
    id: picks
    readonly property bool any: selection.everything || selection.marked > 0
    // The page shows the whole list, not a few of its songs.
    readonly property bool offered: n.view === "tracks" && catalog.count > 0
    // Every song is picked, and some are not here yet.
    readonly property bool partial: selection.everything && n.more
    // How many there are, or -1 while the source does not tell.
    readonly property int count: !selection.everything ? selection.marked
        : !n.more ? catalog.count - selection.marked
        : n.counted && !n.list.query ? n.counted - selection.marked : -1
    readonly property string label: count < 0 ? qsTr("All tracks") : T.tracks(count)
    // They are the open album or playlist, which its source plays under its own name.
    readonly property bool whole: n.page === "detail" && ["album", "playlist"].includes(n.detail.kind)
        && !n.part && count > 0 && count === catalog.total
    // What to do once the rest of a library is here, one after the other, and the songs that were
    // left out of each.
    property var waiting: []

    function has(song) {
        selection.revision;
        return any && selection.has(song);
    }
    // With Ctrl, one more song or one less. With Shift, every song up to this one. The overview of a
    // search shows the closest result apart, so a range there would hold a song that does not show it.
    function point(song, modifiers) {
        if (modifiers & Qt.ShiftModifier && n.view !== "overview")
            selection.extend(song);
        else
            selection.toggle(song);
    }
    // The songs in the order of the list. Those that cannot play are left out.
    function play() {
        // A source that cannot play the playlist in the order of the page gets its songs.
        if (whole && (n.demo || !n.list.playlist || n.list.sourced()))
            n.play(n.detail, false, n.list.playlist ? {page: true, list: catalog, row: 0} : null);
        else
            collect(() => n.playPicked());
    }
    function enqueue(next = false) {
        if (whole && n.list.plain)
            n.enqueue(n.detail, next);
        else
            collect(() => n.enqueuePicked(next));
    }
    function addTo(playlist) {
        collect(() => n.playlists.addPicked(playlist));
    }
    function create(name) {
        collect(() => n.playlists.createPicked(name));
    }
    function remove() {
        const songs = selection.songs();
        selection.clear();
        n.playlists.remove(songs);
    }

    function collect(then) {
        if (!partial) {
            then();
            return;
        }
        waiting = waiting.concat([{act: then, out: selection.leftOut()}]);
        if (n.failed)
            n.retry();
        else
            n.fetch();
    }
    function proceed() {
        if (!waiting.length || n.loading)
            return;
        if (partial && !n.failed) {
            n.fetch();
            return;
        }
        const wanted = waiting, now = selection.leftOut();
        waiting = [];
        if (n.failed) {
            n.alert(qsTr("Some tracks could not be loaded. Nothing was changed."));
            return;
        }
        for (const choice of wanted) {
            selection.leaveOut(choice.out);
            choice.act();
        }
        selection.leaveOut(now);
    }
    property Connections pages: Connections {
        target: n
        function onLoadingChanged() {
            Qt.callLater(picks.proceed);
        }
    }
    // The user wants none of them any more, nor what still waits for the others.
    function cancel() {
        waiting = [];
        selection.clear();
    }
    property Connections end: Connections {
        target: selection
        function onChanged() {
            if (selection.everything || !picks.waiting.length)
                return;
            picks.waiting = [];
            n.alert(qsTr("The selection ended before all tracks were loaded. Nothing was changed."));
        }
    }
}
