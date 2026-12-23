import QtQuick

// How a menu or a dialog comes and goes. `enter` keeps these values, `exit` swaps them.
Transition {
    id: fade
    property real from: 0
    property real to: 1
    enabled: T.fast > 0
    NumberAnimation {
        property: "opacity"
        from: fade.from
        to: fade.to
        duration: T.fast
        easing.type: T.curve
    }
}
