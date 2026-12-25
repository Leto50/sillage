pragma Singleton
import QtQuick

QtObject {
    readonly property var theme: systemApp.theme
    // The fullscreen scene takes its colours from the artwork and is dark whatever the theme, so
    // shared controls and menus use white ink there instead of the theme's own colours.
    property bool immersive: false
    // Too low for full-size titles and cards. Main.qml sets it.
    property bool shortWindow: false
    // Pixels of the screen for one of the window's. Main.qml sets it.
    property real screenScale: 1
    readonly property color bg: theme.background
    readonly property color glassAccent: theme.glassAccent
    // The ink on a surface filled with that accent.
    readonly property color glassInk: theme.glassInk
    readonly property color reflection: theme.reflection
    readonly property real tintStrength: theme.tintStrength / 100
    readonly property real reflectionStrength: theme.reflectionStrength / 100
    readonly property bool solidColumns: theme.columnStyle === "solid"
    readonly property color surface: immersive ? "#1d1e22" : theme.surface
    // The pointer lays a thin veil of ink over a button, and the glass stays visible through it.
    readonly property color hover: Qt.alpha(text, 0.1)
    // The same veil over a button that has a fill of its own.
    function veiled(fill, ink) {
        const veil = 0.1, whole = veil + fill.a * (1 - veil);
        const mixed = (above, below) => (above * veil + below * fill.a * (1 - veil)) / whole;
        return Qt.rgba(mixed(ink.r, fill.r), mixed(ink.g, fill.g), mixed(ink.b, fill.b), whole);
    }
    // Behind a cover that has no picture.
    readonly property color blank: immersive ? hover : theme.hover
    readonly property color line: immersive ? Qt.rgba(1, 1, 1, 0.1) : theme.border
    // Every second row of a list, the current row and the row under the pointer.
    readonly property color band: Qt.alpha(theme.text, 0.043)
    readonly property color lit: Qt.alpha(text, 0.09)
    readonly property color hot: Qt.alpha(text, 0.141)
    // A song that the user picked, at rest and under the pointer.
    readonly property color picked: theme.picked
    readonly property color pickedHot: theme.pickedHot
    // Separators and outlines on glass and on the page itself.
    readonly property color hair: Qt.alpha(text, 0.13)
    // The unplayed part of sliders and waveforms.
    readonly property color groove: immersive ? Qt.rgba(1, 1, 1, 0.28) : theme.border
    readonly property color text: immersive ? "#ffffff" : theme.text
    readonly property color dim: immersive ? Qt.rgba(1, 1, 1, 0.72) : theme.secondary
    readonly property color accent: immersive ? "#ffffff" : theme.accent
    // Buttons that are on. Sliders stay white over the artwork, but these keep the accent.
    readonly property color mark: immersive ? theme.litAccent : theme.accent
    // Ink for what is painted straight on a picture, or on a page that takes its colours from one.
    component ArtworkInk: QtObject {
        required property var roles
        readonly property color bg: roles.background
        readonly property color text: roles.text
        readonly property color dim: roles.dim
        readonly property color focusRing: text
        readonly property color hover: Qt.alpha(text, 0.1)
        readonly property color accent: text
        readonly property color mark: roles.mark
        readonly property color selection: Qt.alpha(mark, 0.14)
        readonly property color picked: roles.picked ?? lit
        readonly property color pickedHot: roles.pickedHot ?? hot
        readonly property color raised: Qt.tint(bg, Qt.alpha(text, 0.08))
        readonly property real pageLuminance: roles.pageLuminance
        // Rows of a list. See the same names below.
        readonly property color band: Qt.alpha("#ffffff", pageLuminance < 0 ? 0.047 : 0.26)
        readonly property color lit: Qt.alpha("#ffffff", pageLuminance < 0 ? 0.09 : 0.52)
        readonly property color hot: Qt.alpha("#ffffff", pageLuminance < 0 ? 0.141 : 0.72)
        readonly property color hair: Qt.alpha(text, 0.18)
        readonly property color line: hair
        readonly property color groove: Qt.alpha(text, 0.21)
        readonly property color shade: pageLuminance < 0 ? Qt.alpha("#161b22", 0.82) : Qt.alpha("#fefdfb", 0.82)
    }
    readonly property ArtworkInk onDark: ArtworkInk { roles: T.theme.darkGlass }
    readonly property ArtworkInk onLight: ArtworkInk { roles: T.theme.lightGlass }
    // A page in the colours of a cover. It stays dark or light as the theme.
    readonly property ArtworkInk tinted: ArtworkInk { roles: T.theme.pageInk }
    readonly property real pageLuminance: theme.pageLuminance
    // White ink on a dark ground.
    readonly property bool dusk: immersive || pageLuminance < 0

    // Warns before something is lost, in text and icons.
    readonly property color danger: dusk ? "#ff7a70" : "#a3220f"
    readonly property color onDanger: dusk ? "#1c0503" : "#ffffff"
    readonly property color ink: immersive ? "#111216" : theme.onAccent
    // The main button of a page and the text on it. The light theme darkens the accent to write
    // with it, but not to fill with it.
    readonly property color fill: immersive ? "#ffffff" : theme.glassAccent
    readonly property color onFill: immersive ? "#111216" : theme.glassInk
    readonly property color focusRing: immersive ? "#ffffff" : theme.focus
    readonly property color shade: immersive ? Qt.rgba(0.05, 0.052, 0.06, 0.24) : surface
    // Dims the window behind a dialog.
    readonly property color scrim: dusk ? Qt.rgba(0, 0, 0, 0.55) : Qt.rgba(0.118, 0.075, 0.094, 0.35)
    // Behind a text that can be typed or copied.
    readonly property color well: dusk ? Qt.rgba(1, 1, 1, 0.06) : Qt.rgba(1, 1, 1, 0.66)
    readonly property color topShade: bg
    readonly property real artOpacity: theme.showBackdrop ? 0.18 : 0
    // The density sets the space between items. Only a low window makes the items smaller.
    readonly property bool compact: theme.density === "compact"
    readonly property bool tight: shortWindow
    readonly property bool fixed: theme.playerStyle === "fixed"
    readonly property bool fullMotion: theme.motion === "full"
    readonly property real pressScale: fullMotion ? 0.94 : 1
    readonly property real coverScale: fullMotion ? 0.98 : 1
    readonly property int tooltipDelay: 550
    readonly property int sliderWidth: 4
    readonly property var swatches: bg.hslLightness > 0.5
        ? ["#823b26", "#932554", "#563591", "#154487", "#00564a", "#674c00"]
        : ["#fea82f", "#ff7297", "#b6a1ff", "#76abff", "#6fe4ba", "#f9c663"]
    readonly property string family: theme.font
    readonly property int body: 14
    readonly property int small: body - 2
    // A family without this weight gives its bold one. For 600 it would give the medium one.
    readonly property int semibold: 620
    readonly property int heading: body + 8
    readonly property int title: body + 24
    readonly property int gap: compact ? 6 : 9
    readonly property int pad: gap * 2
    readonly property int margin: gap * 4
    // Between two buttons of one group.
    readonly property int apart: compact ? 3 : 4
    readonly property int radius: 10
    // Browsing equivalents of the fullscreen card, mode group and round focus ring.
    readonly property int playerRadius: radius * 2
    readonly property int popupRadius: Math.round(radius * 1.6)
    readonly property int focusWidth: border * 2
    readonly property int mediaTitle: body + 4
    readonly property color selection: Qt.alpha(mark, 0.14)
    readonly property color overlay: Qt.alpha(surface, 0.9)
    // A solid control in front of the page, when nothing can blur what lies behind it.
    readonly property color raised: surface
    readonly property int pill: 100
    readonly property int row: compact ? 33 : 39
    readonly property int track: row + 22
    // A song on one line, in the lists that name their columns.
    readonly property int song: tight ? 48 : compact ? 52 : 56
    // Page titles, the rows of the home page and the cards of every page.
    readonly property int pageTitle: tight ? 28 : 36
    readonly property int shelfTitle: tight ? 18 : 21
    readonly property int shelfSpacing: tight ? 16 : compact ? 20 : 26
    readonly property int cardSpacing: tight || compact ? 12 : 16
    readonly property int cardTitle: tight ? 14 : 15
    readonly property int cardCredit: tight ? 12 : 13
    readonly property int cardRadius: tight ? 11 : 15
    // Between a cover and its title.
    readonly property int cardMargin: tight ? 6 : 10
    // Pictures are decoded at a size of their own. The one of a card never follows its width: a
    // column that opens would load every cover of the page again, and leave gaps meanwhile.
    readonly property int cardPixels: Math.min(512, Math.round(320 * screenScale))
    function pixels(width) {
        return width > 200 ? 512 : width > 80 ? 320 : 100;
    }
    // Between two rows of a library page, and the height of a playlist there.
    readonly property int wallSpacing: compact ? 22 : 28
    readonly property int bandHeight: tight ? 108 : 156
    readonly property int cardTitleHeight: Math.ceil(cardTitle * 1.37)
    readonly property int cardCreditHeight: Math.ceil(cardCredit * 1.37)
    readonly property int railWidth: compact ? 196 : 214
    // From the edge of the window to what navigation shows.
    readonly property int railInset: tight ? 11 : 12
    readonly property bool sidebarRight: theme.sidebarPosition === "right"
    property bool showSidebar: true
    readonly property int dock: compact ? 80 : 94
    readonly property bool playerTop: theme.playerPosition === "top"
    readonly property int playerSpace: fixed ? 0 : dock
    readonly property int header: track + pad
    readonly property int pageTop: header + (playerTop && !fixed ? dock + gap : 0)
    // A title may start closer to the toolbar than a row of controls, but not to the player.
    readonly property int titleTop: pageTop - (playerTop && !fixed ? 0 : pad) + (tight || compact ? 0 : 6)
    // The picture at the top of an album, a playlist or a song starts closer in a low window.
    readonly property int headTop: pageTop - (tight ? 12 : 0)
    readonly property int pageBottom: margin + (playerTop ? 0 : playerSpace)
    // A row that an end of its list would cut fades, where nothing marks that end. While rows change
    // places, it is drawn `shift` away from its own.
    function whole(row, list, shift = 0) {
        const top = row.y + shift - list.contentY;
        const hidden = Math.max(0, -top, top + row.height - list.height) / row.height;
        return Math.pow(1 - Math.min(1, hidden), 2);
    }
    readonly property int icon: compact ? 16 : 18
    readonly property int border: 1
    readonly property real muted: 0.45
    readonly property int fast: theme.motion === "off" ? 0 :
        theme.speed === "fast" ? 100 : theme.speed === "slow" ? 225 : 155
    readonly property int slow: fullMotion ? Math.round(fast * 1.6) : 0
    readonly property int curve: Easing.OutCubic

    function clock(s) {
        s = Math.max(0, Math.floor(s || 0));
        return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0");
    }
    // A long playing time, without its seconds.
    function span(s) {
        const minutes = Math.max(1, Math.round(s / 60)), hours = Math.floor(minutes / 60);
        return hours ? qsTr("%1h %2m").arg(hours).arg(minutes % 60) : qsTr("%1m").arg(minutes);
    }
    // The playing time of a whole list.
    function length(s) {
        const minutes = Math.max(1, Math.round(s / 60)), hours = Math.floor(minutes / 60);
        return hours ? qsTr("%1 h %2 min").arg(hours).arg(minutes % 60) : qsTr("%1 min").arg(minutes);
    }
    function tracks(count) {
        return count > 1 ? qsTr("%1 tracks").arg(count) : count === 1 ? qsTr("1 track") : "";
    }
    function albums(count) {
        return count > 1 ? qsTr("%1 albums").arg(count) : count === 1 ? qsTr("1 album") : "";
    }
    function artists(count) {
        return count > 1 ? qsTr("%1 artists").arg(count) : count === 1 ? qsTr("1 artist") : "";
    }
    function playlists(count) {
        return count > 1 ? qsTr("%1 playlists").arg(count) : count === 1 ? qsTr("1 playlist") : "";
    }
    function releases(count) {
        return count > 1 ? qsTr("%1 releases").arg(count) : count === 1 ? qsTr("1 release") : "";
    }
    // Three covers share a row at least, unless they get too small there.
    function fewest(width) {
        return width < 450 ? 2 : 3;
    }
    // How many cards share one row of this width.
    function cards(width) {
        return Math.max(fewest(width), Math.round((width + cardSpacing) / (cardSpacing + (tight ? 147 : 208))));
    }
    // The same for the larger covers of a library page, and for its playlists.
    function wall(width) {
        return Math.max(fewest(width), Math.round((width + cardSpacing) / (tight ? 162 : 256)));
    }
    function bands(width) {
        return Math.max(1, Math.round((width + cardSpacing) / 380));
    }
    function kind(k) {
        return ({
                album: "Album",
                artist: "Artiste",
                playlist: "Playlist",
                radio: qsTr("Radio"),
                station: qsTr("Station"),
                track: "Morceau"
            })[k] || "";
    }
    // What tells two releases or two recordings of one name apart, such as "Live". Some sources
    // repeat the kind of a release there.
    function version(entry) {
        const text = entry.version || "";
        return entry.kind === "album" ? text.replace(/[\s\-–]*\b(?:single|ep)$/i, "") : text;
    }
    // A title and its version as one text.
    function named(entry) {
        const words = version(entry);
        return (entry.title || "") + (words ? " (" + words + ")" : "");
    }
    // An album by the word of its source: a single, a live recording…
    function release(type) {
        return ({
                single: qsTr("Single"),
                ep: qsTr("EP"),
                live: qsTr("Live album"),
                compilation: qsTr("Compilation"),
                soundtrack: qsTr("Soundtrack")
            })[type] || kind("album");
    }
}
