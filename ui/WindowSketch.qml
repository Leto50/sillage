import QtQuick
import QtQuick.Window

// A small drawing of the window that shows what a choice changes. `look` holds the difference:
//   ground   "dark", "light" or "custom", and otherwise the theme of the window
//   columns  "satin", "solid" or "duo"
//   fixed    the player lies on the frame of the window instead of floating over the page
//   top      the player is above the page
//   right    navigation is on the right
//   dense    less space between the covers
// The light of the page is the accent of the theme, so the drawings follow it.
Canvas {
    id: sketch
    property var look: ({})
    readonly property string ground: look.ground || (T.dusk ? "dark" : "light")
    readonly property bool pale: ground === "light"
    readonly property color accent: T.glassAccent
    readonly property color reflection: T.reflection
    readonly property var inks: ({
            dark: {window: "#0c1014", solid: "#0a0b0d", side: ["#2a2623", "#06070a"], page: ["#10151c", "#050608"]},
            light: {window: "#eef0f2", solid: "#f3f4f5", side: ["#e4e8ec", "#fbfaf8"], page: ["#fefdfb", "#fefdfb"]},
            custom: {window: "#120a18", solid: "#120a18", side: ["#3b1f43", "#0d0712"], page: ["#1a1024", "#08050c"]}
        })[ground]
    readonly property int corner: 12
    // A fixed player at the top moves the page and what navigation shows down.
    readonly property bool lowered: !!look.fixed && !!look.top
    // Where the title, the covers and a floating player start, and how wide they are.
    readonly property real inset: look.right ? 0.08 : 0.27
    readonly property real measure: 0.65
    height: Math.round(width / 1.62)
    antialiasing: true
    onLookChanged: requestPaint()
    onInksChanged: requestPaint()
    onAccentChanged: requestPaint()
    onReflectionChanged: requestPaint()
    onWidthChanged: requestPaint()

    // Part of the width and of the height, from the left and from the top.
    function part(x, y, across, down) {
        return Qt.rect(Math.round(x * width), Math.round(y * height), Math.round(across * width), Math.round(down * height));
    }
    function ink(share) {
        return pale ? Qt.rgba(0.03, 0.024, 0.008, share) : Qt.rgba(1, 1, 1, share);
    }
    // The base of a surface under this much light of a color.
    function lit(color, amount) {
        return Qt.tint(pale ? "#fbfaf8" : "#000000", Qt.alpha(color, amount));
    }
    function trace(c, box, radius) {
        c.beginPath();
        c.roundedRect(box.x, box.y, box.width, box.height, radius, radius);
    }
    function fill(c, style, box, radius = 0) {
        c.fillStyle = style;
        trace(c, box, radius);
        c.fill();
    }
    function outline(c, color, box, radius) {
        c.strokeStyle = color;
        c.lineWidth = 1;
        trace(c, Qt.rect(box.x + 0.5, box.y + 0.5, box.width - 1, box.height - 1), radius - 0.5);
        c.stroke();
    }
    function sweep(c, from, to, stops) {
        const gradient = c.createLinearGradient(from.x, from.y, to.x, to.y);
        for (const [place, color] of stops)
            gradient.addColorStop(place, color);
        return gradient;
    }
    function paintNavigation(c) {
        const side = part(look.right ? 0.79 : 0, 0, 0.21, 1);
        if (look.columns !== "solid")
            fill(c, sweep(c, Qt.point(0, side.top), Qt.point(0, side.bottom), look.columns === "duo"
                ? [[0, lit(accent, pale ? 0.45 : 0.5)], [0.58, pale ? "#fbfaf8" : "#0c0d10"], [1, lit(reflection, pale ? 0.25 : 0.39)]]
                : [[0, inks.side[0]], [0.65, inks.side[1]], [1, inks.side[1]]]), side);
        [0.52, 0.38, 0.44, 0.4, 0.48, 0.36].forEach((length, index) =>
            fill(c, ink(pale ? 0.3 : 0.35), Qt.rect(side.x + Math.round(side.width * 0.18),
                Math.round(height * ((lowered ? 0.16 : 0) + (look.fixed ? 0.84 : 1)
                                     * (0.11 + index * 0.08 + (index > 1 ? 0.05 : 0)))),
                Math.round(side.width * length), 3), 1.5));
    }
    function paintPage(c) {
        const page = part(look.right ? 0.026 : 0.21, lowered ? 0.16 : 0.04, 0.764, look.fixed ? 0.8 : 0.92);
        fill(c, sweep(c, Qt.point(page.left, page.top), Qt.point(page.right, page.bottom),
                      [[0, inks.page[0]], [1, inks.page[1]]]), page, 6);
        // An ellipse of light, drawn as a circle in a space that is stretched.
        const reach = Qt.size(page.width * 0.6, page.height * 0.9);
        const centre = Qt.point(page.x + page.width * 0.78, page.y + page.height * 0.72);
        const glow = ground === "custom" ? "#6b2350" : lit(accent, pale ? 0.3 : 0.35);
        const halo = c.createRadialGradient(0, 0, 0, 0, 0, 1);
        halo.addColorStop(0, glow);
        halo.addColorStop(0.75, Qt.alpha(glow, 0));
        c.save();
        c.translate(centre.x, centre.y);
        c.scale(reach.width, reach.height);
        c.fillStyle = halo;
        c.beginPath();
        c.roundedRect((page.x - centre.x) / reach.width, (page.y - centre.y) / reach.height,
                      page.width / reach.width, page.height / reach.height, 6 / reach.width, 6 / reach.height);
        c.fill();
        c.restore();
        outline(c, ink(pale ? 0.13 : 0.18), page, 6);
        fill(c, ink(pale ? 1 : 0.8), Qt.rect(Math.round(inset * width),
            Math.round(height * (lowered ? 0.29 : look.top ? 0.34 : 0.15)), Math.round(width * 0.19), look.dense ? 4 : 5), 2);
    }
    function paintPlayer(c) {
        const dock = look.fixed ? part(0, look.top ? 0 : 0.84, 1, 0.16)
            : part(inset, look.top ? 0.09 : look.dense ? 0.8 : 0.76, measure, look.dense ? 0.11 : 0.15);
        if (look.fixed) {
            // The light of the playing cover, from the edge of the window.
            const glow = Qt.alpha(accent, pale ? 0.32 : 0.4);
            fill(c, sweep(c, Qt.point(0, look.top ? dock.bottom : dock.top), Qt.point(0, look.top ? dock.top : dock.bottom),
                          [[0, Qt.alpha(glow, 0)], [1, glow]]), dock);
        } else {
            fill(c, pale ? Qt.rgba(1, 1, 1, 0.87) : Qt.rgba(0.29, 0.31, 0.353, 0.7), dock, 5);
            outline(c, ink(pale ? 0.2 : 0.25), dock, 5);
        }
        const margin = Math.round(dock.width * 0.05);
        fill(c, ink(0.75), Qt.rect(dock.x + margin, Math.round(dock.y + dock.height * 0.22), dock.width - 2 * margin, 2), 1);
        fill(c, ink(1), Qt.rect(dock.x + margin, Math.round(dock.y + dock.height * 0.76) - 4, Math.round(dock.width * 0.16), 4), 2);
    }
    // Cutting the corners of the window leaves smoother edges than a clip would.
    function roundWindow(c) {
        c.globalCompositeOperation = "destination-out";
        c.fillRule = Qt.OddEvenFill;
        c.fillStyle = "#000000";
        c.beginPath();
        c.rect(-1, -1, width + 2, height + 2);
        c.roundedRect(0, 0, width, height, corner, corner);
        c.fill();
    }
    onPaint: {
        const c = getContext("2d");
        c.reset();
        if (width <= 0 || height <= 0)
            return;
        fill(c, look.columns === "solid" ? inks.solid : inks.window, Qt.rect(0, 0, width, height));
        paintNavigation(c);
        paintPage(c);
        paintPlayer(c);
        roundWindow(c);
    }

    Row {
        id: covers
        readonly property int count: sketch.look.dense ? 6 : 4
        readonly property int size: Math.round((sketch.width * sketch.measure - spacing * (count - 1)) / count)
        x: Math.round(sketch.inset * sketch.width)
        y: Math.round(sketch.height * (sketch.lowered ? 0.42 : sketch.look.top ? 0.46 : 0.28))
        spacing: Math.round(sketch.width * sketch.measure * (sketch.look.dense ? 0.03 : 0.04))
        Repeater {
            model: covers.count
            Cover {
                required property int index
                width: covers.size
                corner: 3
                pixels: Math.ceil(width * Screen.devicePixelRatio)
                color: "transparent"
                outline: "transparent"
                art: "../assets/art/" + index + ".jpg"
            }
        }
    }
}
