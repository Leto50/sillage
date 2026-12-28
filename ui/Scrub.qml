import QtQuick
import QtQuick.Controls

Slider {
    id: s
    padding: 0
    implicitHeight: T.pad
    implicitWidth: T.dock
    focusPolicy: Qt.TabFocus
    // Optional loudness envelope drawn instead of the line, one level per bar. Empty keeps the
    // standard bar.
    property var envelope: []
    readonly property bool waveform: envelope.length > 0
    // The waveform of a page has larger bars, in the colours of the page.
    property QtObject colors: T
    property bool large: false
    // How many bars fit the current width.
    readonly property int envelopeSlots: wave.slots
    // Show the handle without waiting for the pointer.
    property bool anchored: false
    signal commit(real number)
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    onPressedChanged: if (!pressed)
        commit(Math.round(value))
    // Apply a step immediately when there is no press to release.
    onMoved: if (!pressed)
        commit(Math.round(value))
    // Qt 6.8 looks up these names when a screen reader asks for the range.
    readonly property alias minimumValue: s.from
    readonly property alias maximumValue: s.to
    // Override the actions the slider already advertises. Attached signal handlers would
    // list each action twice, and the default actions change the value without a move.
    function accessibleIncreaseAction() { step(true); }
    function accessibleDecreaseAction() { step(false); }
    function step(forward) {
        if (!enabled || !visible || pressed)
            return;
        const before = value;
        if (forward)
            increase();
        else
            decrease();
        if (value !== before)
            moved();
    }
    background: Item {
        Rectangle {
            visible: !s.waveform
            width: parent.width
            height: s.hovered || s.pressed ? T.sliderWidth * 1.5 : T.sliderWidth
            y: (parent.height - height) / 2
            radius: height
            color: s.colors.groove
            Rectangle {
                height: parent.height
                width: parent.width * s.visualPosition
                color: s.hovered ? s.colors.accent : s.colors.text
                radius: height
            }
        }
        WaveformBars {
            id: wave
            anchors.fill: parent
            visible: s.waveform
            step: s.large ? 5 : 3
            gap: s.large ? 2 : 1
            rounded: s.large
            values: s.envelope
            progress: s.visualPosition
            base: s.large ? Qt.alpha(s.colors.text, 0.36) : s.colors.groove
            fill: s.hovered || s.pressed ? s.large ? s.colors.mark : s.colors.accent : s.colors.text
        }
    }
    handle: Rectangle {
        color: s.colors.text
        width: s.waveform ? T.sliderWidth : T.small
        height: s.waveform ? s.height : width
        radius: width
        x: (s.width - width) * s.visualPosition
        y: (s.height - height) / 2
        opacity: s.anchored && !s.waveform || s.hovered || s.pressed || s.visualFocus ? 1 : 0
        // The outline stands off the handle, which may have almost the same colour.
        Rectangle {
            anchors.fill: parent
            anchors.margins: -4
            visible: s.visualFocus
            radius: width
            color: "transparent"
            border.width: T.focusWidth
            border.color: s.colors.focusRing
        }
        Behavior on opacity {
            enabled: T.fast > 0
            NumberAnimation {
                duration: T.fast
                easing.type: T.curve
            }
        }
    }
}
