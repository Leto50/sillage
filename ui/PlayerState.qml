import Sillage 1.0
import QtQuick

// What the source can do, what plays now and the queue around it. Demo mode has its own player.
QtObject {
    property bool demo: demoMode
    readonly property bool online: demo || sourceSession.connected
    readonly property bool canBrowse: online && player.supports(Source.Catalog)
    // The home page needs either the library shelves or the source's own shelves.
    readonly property bool canHome: canBrowse || online && player.supports(Source.Discovery)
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
    readonly property bool canRepeat: canPlay && player.supports(Source.Repeating)
    readonly property bool canLyrics: online && (demo || player.supports(Source.Lyrics))

    property DemoPlayer demoPlayer: DemoPlayer {}
    property var now: demo ? demoPlayer.song : player.state.current
    property bool playing: demo ? !demoPlayer.paused : player.state.playing
    // Some outputs can only stop.
    readonly property bool canPause: demo || player.state.canPause
    // What the button of the playing song does.
    readonly property string toggleGlyph: !playing ? "play" : canPause ? "pause" : "stop"
    readonly property string toggleHint: !playing ? qsTr("Play") : canPause ? qsTr("Pause") : qsTr("Stop playback")
    // The queue reached its end. Its last song stays in the player, but nothing goes on from there.
    readonly property bool ended: !demo && player.state.ended
    // The keys of the song in the player. A list may know it by another one than the queue does.
    readonly property var songKeys: [now.key || ""].concat(Array.from(demo ? [] : player.state.aliases))
    // The same for the album, artist or playlist that it comes from.
    readonly property var originKeys: demo ? [demoPlayer.origin.key] : player.state.originKeys
    function playsNow(key) {
        return !!key && !ended && songKeys.includes(key);
    }
    // Whether this song plays, or what the music comes from. A pause changes nothing to it.
    function isCurrent(item) {
        return playsNow(item.key) || !!item.key && !ended && originKeys.includes(item.key);
    }
    property var next: demo ? demoPlayer.upcoming : player.queue
    // Earlier entries, the current one and upcoming ones, in queue order.
    readonly property var entries: demo ? demoPlayer.entries : player.entries
    readonly property int currentEntry: demo ? demoPlayer.tape.at : player.currentEntry
    // Everything before the current entry, listed or not.
    readonly property int earlierCount: demo ? demoPlayer.tape.at : player.earlierCount
    // What the current entry was played from. It has no title when the source does not know it.
    readonly property var origin: demo ? demoPlayer.origin : player.state.origin
    // Place of the current entry in its playlist, and the size of that playlist, or zeros.
    readonly property int originPlace: demo ? demoPlayer.place : player.state.originPlace
    readonly property int originSize: demo ? demoPlayer.size : player.state.originSize
    // Everything after the current entry. The time is -1 while it is unknown.
    readonly property int upcomingCount: demo ? demoPlayer.upcoming.length : player.upcomingCount
    readonly property int upcomingTime: demo ? demoPlayer.time : player.upcomingTime
    readonly property bool upcomingPartial: !demo && player.upcomingPartial
    readonly property bool canClearUpcoming: {
        player.mediaRevision;
        return demo ? demoPlayer.upcoming.length > 0 : online && player.canClearUpcoming();
    }
    // Undefined when the output cannot end the playback by itself.
    readonly property var stopsAfterCurrent: demo ? demoPlayer.stops : player.state.stopsAfterCurrent
    readonly property bool canStopAfterCurrent: demo || player.state.canStopAfterCurrent

    function canRemove(item) {
        player.mediaRevision;
        return demo ? demoPlayer.holds(item.id)
            : online && !!item.id && player.canRemoveUpcoming(item.output || "", item.queue || "", item.id);
    }
    function removeUpcoming(item) {
        if (!canRemove(item))
            return;
        if (demo)
            demoPlayer.remove(item.id);
        else
            player.removeUpcoming(item.output, item.queue, item.id);
    }
    // The view where the user drags an entry of the queue, if any.
    property Item mover
    // An entry moves by one step, around the change of the queue.
    signal stepping(string id, string place)
    signal stepped(string id)
    function canMove(item) {
        player.mediaRevision;
        return demo ? demoPlayer.holds(item.id)
            : online && !!item.id && player.canMoveUpcoming(item.output || "", item.queue || "", item.id);
    }
    // The entry takes the place of another one, which makes room for it.
    function moveUpcoming(item, place) {
        if (!canMove(item))
            return;
        if (demo)
            demoPlayer.move(item.id, place);
        else
            player.moveUpcoming(item.output, item.queue, item.id, place);
    }
    // The entry this many places further, or nothing at an end of what can move.
    function upcomingNear(item, steps) {
        if (!canMove(item))
            return "";
        return demo ? next[next.findIndex(row => row.id === item.id) + steps]?.id ?? ""
                    : player.upcomingNear(item.id, steps);
    }
    function stepUpcoming(item, steps) {
        const place = upcomingNear(item, steps);
        if (!place)
            return;
        stepping(item.id, place);
        moveUpcoming(item, place);
        stepped(item.id);
    }
    function clearUpcoming() {
        if (demo)
            demoPlayer.follow([]);
        else
            player.clearUpcoming();
    }
    function numberQueue(wanted) {
        if (!demo)
            player.numberQueue(wanted);
    }
    // The source lists a part of a long queue.
    function listMore(earlier) {
        if (!demo)
            player.listMore(earlier);
    }
    function listLess() {
        if (!demo)
            player.listLess();
    }
    function stopAfterCurrent(stop) {
        if (demo)
            demoPlayer.stops = stop;
        else
            player.stopAfterCurrent(stop);
    }
}
