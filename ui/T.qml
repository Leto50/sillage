pragma Singleton
import QtQuick
import QtCore

QtObject {
    property Settings prefs: Settings {
        category: "appearance"
        property bool animations: true
        property bool compact: false
        property string accent: ""
        property bool showSidebar: true
    }
    readonly property var custom: systemApp.theme
    readonly property color bg: custom.background || "#111114"
    readonly property color rail: custom.sidebar || "#09090b"
    readonly property color surface: custom.surface || "#fa1c1c20"
    readonly property color hover: custom.hover || "#18ffffff"
    readonly property color line: custom.border || "#22ffffff"
    readonly property color text: custom.text || "#fcfaf9"
    readonly property color dim: custom.secondary || "#aaa8ad"
    readonly property color accent: prefs.accent || custom.accent || "#ff7866"
    readonly property color ink: custom.onAccent || "#210e0b"
    readonly property color shade: "#55000000"
    readonly property color topShade: "#88000000"
    readonly property color artShade: "#20000000"
    readonly property real artOpacity: 0.78
    readonly property real artFade: 0.59
    readonly property real pressScale: 0.94
    readonly property real coverScale: 0.98
    readonly property int tooltipDelay: 550
    readonly property int sliderWidth: 4
    readonly property var swatches: ["#ff7866", "#fa5179", "#b6a1ff", "#64bbff", "#6fe4ba", "#f9c663"]
    readonly property string family: custom.font || "Noto Sans"
    readonly property int body: custom.size || 14
    readonly property int small: body - 2
    readonly property int heading: body + 8
    readonly property int title: body + 24
    readonly property int gap: prefs.compact ? 6 : (custom.spacing || 9)
    readonly property int pad: gap * 2
    readonly property int margin: gap * 4
    readonly property int radius: custom.radius ?? 10
    readonly property int pill: 100
    readonly property int row: prefs.compact ? 33 : 39
    readonly property int track: row + 16
    readonly property int railWidth: custom.sidebarWidth || 214
    readonly property int dock: 94
    readonly property int icon: 18
    readonly property int border: 1
    readonly property real muted: 0.45
    readonly property int fast: prefs.animations ? (custom.duration ?? 155) : 0
    readonly property int slow: fast * 1.6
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
                track: "Morceau"
            })[k] || "";
    }
}
