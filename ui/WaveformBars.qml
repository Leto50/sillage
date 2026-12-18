import QtQuick

// Vertical bars for a loudness envelope. `values` holds one level between 0 and 1 per bar.
// Each colour is painted once per size or data change. Progress only moves a clip, so playback
// adds no repaint.
Item {
    id: bars
    property var values: []
    property color base: T.groove
    property color fill: T.text
    property real progress: 0
    // Width of one bar plus its gap, in logical pixels.
    readonly property int step: 3
    readonly property int slots: Math.max(0, Math.floor(width / step))

    component Layer: Canvas {
        property color tint
        width: bars.width
        height: bars.height
        onTintChanged: requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d");
            ctx.reset();
            const count = bars.values.length;
            if (!count || width <= 0 || height <= 0)
                return;
            ctx.fillStyle = tint;
            const slot = width / count;
            const bar = Math.max(1, slot - 1);
            for (let i = 0; i < count; ++i) {
                // Quiet passages keep a visible line, so the track length stays readable.
                const level = Math.max(2, Math.round(bars.values[i] * height));
                ctx.fillRect(i * slot, Math.round((height - level) / 2), bar, level);
            }
        }
    }
    onValuesChanged: {
        played.requestPaint();
        remaining.requestPaint();
    }
    Layer {
        id: remaining
        tint: bars.base
    }
    Item {
        width: Math.round(bars.width * Math.max(0, Math.min(1, bars.progress)))
        height: bars.height
        clip: true
        Layer {
            id: played
            tint: bars.fill
        }
    }
}
