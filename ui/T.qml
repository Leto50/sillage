pragma Singleton
import QtQuick
import QtCore

QtObject {
    property Settings prefs: Settings {
        category: "appearance"
        property bool animations: true
        property bool compact: false
        property string accent: ""
    }
    readonly property var theme: systemApp.theme
    readonly property color bg: theme.background
    readonly property color rail: theme.sidebar
    readonly property color surface: theme.surface
    readonly property color hover: theme.hover
    readonly property color line: theme.border
    readonly property color text: theme.text
    readonly property color dim: theme.secondary
    readonly property color accent: prefs.accent || theme.accent
    readonly property color ink: prefs.accent ? "#000000" : theme.onAccent
    readonly property color focusRing: theme.focus
    readonly property color shade: theme.shade
    readonly property color topShade: theme.topShade
    readonly property color artShade: theme.artShade
    readonly property real artOpacity: theme.showBackdrop ? theme.artOpacity : 0
    readonly property real artFade: theme.artFade
    readonly property real pressScale: fast > 0 ? theme.pressScale : 1
    readonly property real coverScale: fast > 0 ? theme.coverScale : 1
    readonly property int tooltipDelay: theme.tooltipDelay
    readonly property int sliderWidth: theme.sliderThickness
    readonly property var swatches: ["#fea82f", "#fa5179", "#b6a1ff", "#2f85fe", "#6fe4ba", "#f9c663"]
    readonly property string family: theme.font
    readonly property int body: theme.size
    readonly property int small: body - theme.smallOffset
    readonly property int heading: body + theme.headingOffset
    readonly property int title: body + theme.titleOffset
    readonly property int gap: prefs.compact ? theme.compactSpacing : theme.spacing
    readonly property int pad: gap * 2
    readonly property int margin: gap * 4
    readonly property int radius: theme.radius
    readonly property int pill: 100
    readonly property int row: prefs.compact ? theme.compactRowHeight : theme.rowHeight
    readonly property int track: row + theme.trackExtraHeight
    readonly property int railWidth: theme.sidebarWidth
    readonly property bool sidebarRight: theme.sidebarPosition === "right"
    property string sidebarPreference: String(prefs.value("showSidebar", "theme"))
    readonly property bool showSidebar: sidebarPreference === "true"
                                        || (sidebarPreference !== "false" && theme.showSidebar)
    readonly property int dock: Math.max(theme.playerHeight, row + pad + gap * 2)
    readonly property bool playerTop: theme.playerPosition === "top"
    readonly property int playerSpace: theme.showPlayer ? dock : 0
    readonly property int header: track + pad
    readonly property int pageTop: header + (playerTop ? playerSpace + (playerSpace ? gap : 0) : 0)
    readonly property int pageBottom: margin + (playerTop ? 0 : playerSpace)
    readonly property int icon: theme.iconSize
    readonly property int border: theme.borderWidth
    readonly property real muted: theme.disabledOpacity
    readonly property int fast: prefs.animations ? theme.duration : 0
    readonly property int slow: Math.round(fast * theme.slowFactor)
    readonly property int curve: ({ outCubic: Easing.OutCubic, inOutQuad: Easing.InOutQuad,
                                     linear: Easing.Linear })[theme.easing]

    function setSidebar(preference) {
        sidebarPreference = String(preference);
        prefs.setValue("showSidebar", sidebarPreference);
    }

    function clock(s) {
        s = Math.max(0, Math.floor(s || 0));
        return Math.floor(s / 60) + ":" + String(s % 60).padStart(2, "0");
    }
    function kind(k) {
        return ({
                album: "Album",
                artist: "Artiste",
                playlist: "Playlist",
                track: "Morceau"
            })[k] || "";
    }
}
