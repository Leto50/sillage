import QtQuick
import "Demo.js" as Demo

// What plays in the demo. No source keeps a queue for it, so this does: songs in their order, and
// the place of the one that plays.
QtObject {
    id: deck
    property bool paused: true
    property int volume: 65
    property bool stops: false
    property var favorites: ({track2: true, track6: true})
    // Both change at once, so that nobody sees one without the other.
    property var tape: ({at: 2, songs: line([10, 11].map(index => Demo.make("track", index))
        .concat(Demo.list("tracks")).map((song, index) => Object.assign(song, {number: index + 1})), "demo-0-", true)})
    // The song that plays. It stays the same while the queue changes around it.
    property var song: Demo.make("track", 0)
    // The album or playlist that the songs come from, if any, and how many a playlist has.
    property var origin: Demo.list("playlists")[0]
    property int size: 14
    property int starts: 0

    readonly property var upcoming: tape.songs.slice(tape.at + 1)
    readonly property int time: upcoming.reduce((sum, row) => sum + row.duration, 0)
    readonly property int place: tape.songs[tape.at].number
    readonly property var entries: tape.songs.map((row, index) => Object.assign({}, row,
        {place: index < tape.at ? "earlier" : index > tape.at ? "upcoming" : "current"}))

    // Songs as entries of the queue. Those of a playlist keep their numbers. An entry can leave the
    // queue, not the playlist.
    function line(songs, name, numbered) {
        return songs.map((song, index) => Object.assign({}, song, {
            id: name + index, removable: true, movable: true,
            number: numbered ? song.number || 0 : 0, playlist: "", entry: ""
        }));
    }
    function go(songs, at) {
        tape = {songs, at};
        song = Object.assign({}, songs[at], {id: ""});
        paused = false;
    }
    // A playlist tells how many songs it has.
    function start(songs, source, held) {
        if (!songs.length)
            return;
        origin = source;
        size = held;
        go(line(songs, "demo-" + ++starts + "-", held > 0), 0);
    }
    function add(songs, soon) {
        const rows = line(songs, "demo-" + ++starts + "-", false);
        follow(soon ? rows.concat(upcoming) : upcoming.concat(rows));
    }
    function jump(id) {
        const at = tape.songs.findIndex(row => row.id === id);
        if (at >= 0)
            go(tape.songs, at);
    }
    function step(steps) {
        if (tape.songs[tape.at + steps])
            go(tape.songs, tape.at + steps);
    }
    function follow(rows) {
        tape = {songs: tape.songs.slice(0, tape.at + 1).concat(rows), at: tape.at};
    }
    function holds(id) {
        return !!id && upcoming.some(row => row.id === id);
    }
    function remove(id) {
        follow(upcoming.filter(row => row.id !== id));
    }
    // The entry takes the place of another one, which makes room for it.
    function move(id, place) {
        const rows = upcoming.filter(row => row.id !== id);
        rows.splice(upcoming.findIndex(row => row.id === place), 0, upcoming.find(row => row.id === id));
        follow(rows);
    }
}
