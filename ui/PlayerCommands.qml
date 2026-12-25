import Sillage 1.0
import QtQuick
import "Demo.js" as Demo

// What the user asks of the player, and of the songs, albums and playlists that the pages show.
PlayerState {
    property PlaylistStore playlists
    // The open album, artist, playlist or song, and how the user looks at its list.
    property var detail: ({})
    property OpenList list
    signal alert(string msg)
    // Something should play, but there is nowhere to play it yet. `start` plays it on the output that
    // the user chooses.
    signal outputWanted(var start)
    // The songs that the user starts, in their order, and whether they have a place in a list. There
    // are none for an album, an artist or a playlist as a whole.
    signal started(var songs, bool placed)
    readonly property bool homeless: canOutput && !player.state.id && !player.state.waiting
    property VolumeState volume: VolumeState {
        usable: canPlay && player.supports(Source.VolumeControl) && reported >= 0
        output: demo ? "" : player.state.id
        reported: demo ? demoPlayer.volume : player.state.volume
        onWanted: to => cmd(Source.Volume, to)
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
    // A station builds its track list while it plays, so it is only started, never queued.
    function canQueueItem(item) {
        return canEnqueue && item.playable !== false && item.kind !== "station";
    }
    function enqueue(item, next = false) {
        if (!canQueueItem(item))
            return;
        if (demo)
            demoPlayer.add(demoSongs(item), next);
        else
            player.enqueue(item.key, next);
    }
    // The songs picked in the list, in its order.
    function playPicked() {
        const keys = selection.keys(true);
        if (!canPlay || !keys.length)
            return;
        if (demo) {
            started(keys, true);
            demoPlayer.start(playablePicks(), {}, 0);
        } else if (homeless) {
            outputWanted(() => send(keys));
        } else {
            send(keys);
        }
    }
    // The songs play one by one, so their source does not know what they come from.
    function send(keys) {
        started(keys, true);
        player.playSongs(keys);
    }
    function enqueuePicked(next) {
        if (!canEnqueue)
            return;
        if (demo)
            demoPlayer.add(playablePicks(), next);
        else
            player.enqueueSongs(selection.keys(true), next);
    }
    function playablePicks() {
        return selection.songs().filter(song => song.playable !== false);
    }
    function playQueued(item) {
        if (item.playable === false)
            return;
        if (demo)
            demoPlayer.jump(item.id);
        else
            player.playQueued(item.output || "", item.queue || "", item.id || "", item.index);
    }
    function toggle(item, place = null) {
        if (isCurrent(item))
            cmd(Source.Toggle);
        else
            play(item, false, place);
    }
    // Starts something from its beginning. The place of a song says what follows it: `{list, row}` is
    // the rest of a list, and `page` tells that the open album or playlist is what plays there.
    // Without a place, it is alone. A playlist has one too when the page shows it in another way.
    function play(item, shuffle = false, place = null) {
        if (!canPlay || (shuffle && !canShuffle) || item.playable === false) return;
        const song = shuffle ? null : startOf(item, place);
        if (demo) {
            playDemo(item, song, place);
            return;
        }
        if (homeless) {
            outputWanted(() => play(item, shuffle, place));
            return;
        }
        // A library has far more songs than a queue needs.
        const most = 100;
        if (song && place.page && list.sourced()) {
            const course = place.list.course(song, place.row, most);
            const keys = course.songs.map(row => row.key);
            started(keys.concat(course.start || []), true);
            player.playSongs(keys, course.start ? detail.key : "", course.start, list.order, list.reversed);
        } else if (song && place.list) {
            send(place.list.following(song, place.row, most).map(row => row.key));
        } else if (song) {
            started([song.key], true);
            player.play(detail.key, song.key, false);
        } else {
            started(item.kind === "track" ? [item.key] : [], false);
            player.play(item.key, "", shuffle);
        }
    }
    // The song of the list to start with, if any. A radio in a playlist plays alone.
    function startOf(item, place) {
        if (item.kind === "track")
            return place ? item : null;
        return item.key === detail.key && place?.list?.count && !list.plain ? place.list.at(place.row) : null;
    }
    function demoSongs(item) {
        return item.kind === "track" ? [item] : item.kind === "playlist" ? playlists.tracks(item)
            : Demo.detail(item).filter(song => song.kind === "track");
    }
    function playDemo(item, song, place) {
        const source = item.kind !== "track" ? item : place?.page ? detail : {};
        const songs = song && place.list ? place.list.following(song, place.row, 1000)
            : demoSongs(source.key ? source : item);
        const from = song ? Math.max(0, songs.findIndex(row => row.key === song.key)) : 0;
        const rest = songs.slice(from);
        started(song || item.kind === "track" ? rest.map(row => row.key) : [], !!song);
        demoPlayer.start(rest, source, source.kind === "playlist" ? playlists.tracks(source).length : 0);
    }
    function shuffle() {
        cmd(Source.Shuffle, player.state.shuffle ? 0 : 1);
    }
    // The whole queue again, then the same song again, then neither.
    function repeat() {
        cmd(Source.RepeatMode, (player.state.repeat + 1) % 3);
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
}
