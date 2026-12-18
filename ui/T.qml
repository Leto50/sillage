pragma Singleton
import QtQuick

QtObject {
    readonly property var theme: systemApp.theme
    readonly property color bg: theme.background
    readonly property color rail: theme.sidebar
    readonly property color surface: theme.surface
    readonly property color hover: theme.hover
    readonly property color line: theme.border
    readonly property color text: theme.text
    readonly property color dim: theme.secondary
    readonly property color accent: theme.accent
    readonly property color ink: theme.onAccent
    readonly property color focusRing: theme.focus
    readonly property color shade: surface
    readonly property color topShade: bg
    readonly property color artShade: Qt.alpha(bg, 0)
    readonly property real artOpacity: theme.showBackdrop ? 0.18 : 0
    readonly property real artFade: 0.68
    readonly property bool compact: theme.density === "compact"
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
    readonly property int heading: body + 8
    readonly property int title: body + 24
    readonly property int gap: compact ? 6 : 9
    readonly property int pad: gap * 2
    readonly property int margin: gap * 4
    readonly property int radius: 10
    readonly property int pill: 100
    readonly property int row: compact ? 33 : 39
    readonly property int track: row + 22
    readonly property int cardMinWidth: compact ? 164 : 192
    readonly property int cardCaptionHeight: 2 * (Math.ceil(body * 1.25) + Math.ceil(small * 1.25)) + gap + pad
    readonly property int railWidth: compact ? 196 : 214
    readonly property bool sidebarRight: theme.sidebarPosition === "right"
    property bool showSidebar: true
    readonly property int dock: compact ? 80 : 94
    readonly property bool playerTop: theme.playerPosition === "top"
    readonly property int playerSpace: fixed ? 0 : dock
    readonly property int header: track + pad
    readonly property int pageTop: header + (playerTop && !fixed ? dock + gap : 0)
    readonly property int pageBottom: margin + (playerTop ? 0 : playerSpace)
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
}
