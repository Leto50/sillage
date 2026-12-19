import QtQuick

// Even, gentle wheel steps over a list. The list moves like a weight on a damped spring: it starts
// and stops softly, and a new target bends the motion instead of starting it again. Fingers on a
// touchpad already move by the pixel, so they keep the behaviour of the list.
MouseArea {
    id: wheel
    required property Flickable view
    // Distance of one notch, with the usual three lines per notch.
    property real step: 120
    // Where a step that leads from one position to another really ends.
    property var aim: (from, to) => to
    // The user moves the list, or it goes somewhere by itself.
    readonly property bool moving: spring.running && !spring.own
    readonly property bool sliding: spring.running && spring.own
    signal scrolled
    signal arrived

    function stop() {
        spring.halt();
    }
    function slide(to) {
        spring.go(to, true);
    }
    anchors.fill: view
    acceptedButtons: Qt.NoButton
    // A mouse area brings its own arrow. Leave the pointer to the links and buttons of the list.
    cursorShape: undefined
    onWheel: event => {
        const turn = event.angleDelta.y / 120;
        // Wayland gives pixels for a mouse wheel too, so only the phase tells fingers from it. The
        // property has no documentation. Without it, everything counts as a wheel.
        const fingers = (event.phase ?? Qt.NoScrollPhase) !== Qt.NoScrollPhase;
        if (turn)
            scrolled();
        if (!turn || fingers) {
            if (turn)
                stop();
            event.accepted = false;
            return;
        }
        // Finer wheels send a notch in parts, and the first one may already go all the way.
        if (spring.running && spring.spare * turn > 0) {
            spring.spare = spring.spare > 0 ? Math.max(0, spring.spare - turn) : Math.min(0, spring.spare - turn);
            return;
        }
        // Notches add up, so a fast turn goes far.
        const from = spring.running ? spring.goal : view.contentY;
        const end = Math.max(view.originY, view.originY + view.contentHeight - view.height);
        const free = from - turn * step * Application.styleHints.wheelScrollLines / 3;
        const to = aim(from, free);
        spring.spare = to !== free && Math.abs(turn) < 1 ? Math.sign(turn) - turn : 0;
        spring.go(Math.round(Math.max(view.originY, Math.min(to, end))), false);
    }
    QtObject {
        id: spring
        property real goal: 0
        // In pixels per second.
        property real speed: 0
        property bool own: false
        // What is left of a notch that has already done its work.
        property real spare: 0
        // Nine tenths of the way take about one and a half times the usual duration.
        readonly property real pull: 2700 / Math.max(1, T.fast)
        // Animations follow the time of the display, which is steadier than the real one.
        property real time: 0
        property real last: 0
        readonly property bool running: clock.running
        readonly property NumberAnimation clock: NumberAnimation {
            target: spring
            property: "time"
            from: 0
            to: 600
            duration: 600000
        }

        function go(target, alone) {
            goal = target;
            own = alone;
            if (T.fast) {
                if (!running) {
                    last = 0;
                    clock.start();
                }
                return;
            }
            halt();
            wheel.view.contentY = goal;
        }
        function halt() {
            clock.stop();
            speed = 0;
        }
        onTimeChanged: {
            const past = Math.min(time - last, 0.05);
            last = time;
            if (past <= 0 || !running)
                return;
            // The exact motion of a critically damped spring, at any frame rate.
            const gap = wheel.view.contentY - goal;
            const push = (speed + pull * gap) * past, fade = Math.exp(-pull * past);
            const left = (gap + push) * fade;
            speed = (speed - pull * push) * fade;
            if (Math.abs(left) > 0.4 || Math.abs(speed) > 20) {
                wheel.view.contentY = goal + left;
                return;
            }
            wheel.view.contentY = goal;
            halt();
            if (own)
                wheel.arrived();
        }
    }
}
