import QtQuick

// Where the parts of a song go in a list. The rows and the names above them share one of these, so
// that they line up and a list measures its columns once.
QtObject {
    id: columns
    enum Form { Library, Album, Brief, Queue }
    required property real width
    property int form: SongColumns.Library
    property bool numbered: false
    // A source without favourites leaves no gap for them.
    property bool hearts: true
    // The artist that the page of an album names already, and whether every song has the same one.
    // Other songs name theirs.
    property string artist: ""
    property bool uniform: false
    function repeats(name) {
        return album && (!name || !!artist && name.trim().toLowerCase() === artist.trim().toLowerCase());
    }
    readonly property bool library: form === SongColumns.Library
    readonly property bool album: form === SongColumns.Album
    readonly property bool brief: form === SongColumns.Brief
    readonly property bool queue: form === SongColumns.Queue
    // Not enough room for every column. The library drops the album, and an album puts its other
    // artists under the title.
    readonly property bool slim: width < 760
    // What an open panel leaves of a small window. The library puts the artist under the title too,
    // and leaves the favourites to the menu.
    readonly property bool tiny: library && width < 520
    readonly property bool stacked: brief || queue || tiny || album && slim && !uniform
    readonly property int height: brief ? (T.tight ? 47 : 54) : T.song

    readonly property int pad: queue ? 8 : brief || T.tight ? 10 : 14
    readonly property int gap: queue || tiny ? 10 : brief ? 12 : library ? (T.tight ? 12 : 16) : (T.tight ? 11 : 14)
    readonly property int number: numbered ? 19 : 0
    readonly property int cover: queue ? (T.tight ? 34 : 42) : brief || library ? (T.tight ? 36 : 40) : 0
    readonly property int heart: hearts && !queue && !tiny ? 16 : 0
    readonly property int time: library ? 42 : queue ? 34 : 38
    readonly property int menu: 17

    readonly property real coverX: pad + (number ? number + gap : 0)
    readonly property real titleX: coverX + (cover ? cover + gap : 0)
    readonly property real menuX: width - pad - menu
    readonly property real timeX: menuX - gap - time
    readonly property real heartX: timeX - (heart ? gap + heart : 0)
    // The library shares what is left between its columns. An album keeps most of it for titles.
    readonly property real room: Math.max(0, heartX - gap - titleX)
    readonly property real share: slim ? (room - gap) / 2.3 : (room - 2 * gap) / 3.55
    readonly property real artistWidth: stacked || uniform ? 0 : library ? share : (width - 2 * pad) * 0.33
    readonly property real albumWidth: library && !slim ? share : 0
    readonly property real titleWidth: Math.max(0, room - (artistWidth ? artistWidth + gap : 0)
        - (albumWidth ? albumWidth + gap : 0))
    readonly property real artistX: titleX + titleWidth + gap
    readonly property real albumX: artistX + artistWidth + gap
}
