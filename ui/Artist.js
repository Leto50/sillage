.pragma library
// How the artist page orders what its source lists.

// Singles and EPs have a shelf of their own.
const short = ["single", "ep"];

function when(release) {
    return release.releaseDate || (release.year ? String(release.year) : "");
}

// Dates and years sort as text. A release without either comes last, and is never the latest one.
function arrange(items) {
    const releases = items.filter(item => item.kind === "album")
        .sort((one, other) => when(other).localeCompare(when(one)));
    return {
        tracks: items.filter(item => item.kind === "track"),
        albums: releases.filter(item => !short.includes(item.albumType)),
        singles: releases.filter(item => short.includes(item.albumType)),
        latest: releases.length && when(releases[0]) ? releases[0] : {}
    };
}

// Sources write the same genre in several ways.
function genres(artist, most) {
    return (artist.genres || []).filter(Boolean).slice(0, most)
        .map(name => name.charAt(0).toUpperCase() + name.slice(1));
}
