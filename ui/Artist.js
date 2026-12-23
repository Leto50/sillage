.pragma library
// How the artist page orders what its source lists.

function when(release) {
    return release.releaseDate || (release.year ? String(release.year) : "");
}

// Dates and years sort as text. A release without either comes last, and is never the latest one.
// The source decides the type of a release. What has a shelf of its own is not among the albums.
function arrange(items) {
    const releases = items.filter(item => item.kind === "album")
        .sort((one, other) => when(other).localeCompare(when(one)));
    const singles = releases.filter(item => ["single", "ep"].includes(item.albumType));
    const compilations = releases.filter(item => item.albumType === "compilation");
    return {
        tracks: items.filter(item => item.kind === "track"),
        albums: releases.filter(item => !singles.includes(item) && !compilations.includes(item)),
        singles,
        compilations,
        latest: releases.length && when(releases[0]) ? releases[0] : {}
    };
}

// Sources write the same genre in several ways.
function genres(artist, most) {
    return (artist.genres || []).filter(Boolean).slice(0, most)
        .map(name => name.charAt(0).toUpperCase() + name.slice(1));
}
