import Sillage 1.0
import QtQuick
import "Demo.js" as Demo

// What the user asks of the player, and of the songs, albums and playlists that the pages show.
PlayerState {
    property PlaylistStore playlists
    // The open album, artist, playlist or song.
    property var detail: ({})
    signal alert(string msg)
    // Something should play, but there is nowhere to play it yet. `start` plays it on the output that
    // the user chooses.
    signal outputWanted(var start)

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
}
