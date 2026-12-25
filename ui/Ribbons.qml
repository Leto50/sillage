import QtQuick

// Fifteen threads that cross behind the mark of the app, from the accent to the reflection colour.
Canvas {
    id: ribbons
    // The page of the drawing is 310 wide.
    readonly property real unit: width / 310
    readonly property var inks: [T.glassAccent, T.text, T.reflection]
    onInksChanged: requestPaint()

    // The colour of the threads at this place, faded near the mark.
    function ink(place, strength) {
        const way = (place + 25) / 364;
        const from = way < 0.48 ? inks[0] : inks[1], to = way < 0.48 ? inks[1] : inks[2];
        const share = way < 0.48 ? way / 0.48 : (way - 0.48) / 0.52;
        return Qt.alpha(Qt.tint(from, Qt.alpha(to, share)), strength);
    }
    onPaint: {
        const ctx = getContext("2d");
        ctx.reset();
        ctx.scale(unit, unit);
        const thread = ctx.createLinearGradient(0, 0, 310, 0);
        for (const [place, strength] of [[0, 1], [74, 0.65], [130, 0], [180, 0], [236, 0.65], [310, 1]])
            thread.addColorStop(place / 310, ink(place, strength));
        ctx.strokeStyle = thread;
        ctx.lineWidth = 0.92;
        for (let i = 0; i < 15; ++i) {
            ctx.beginPath();
            ctx.moveTo(-25, 109 - 4 * i);
            ctx.bezierCurveTo(56, 104 - 5 * i, 79, 8 + 7 * i, 154, 78);
            ctx.bezierCurveTo(229, 148 - 7 * i, 254, 185 - 8 * i, 339, 30 + 3 * i);
            ctx.stroke();
        }
    }
}
