import QtQuick

// A round button on glass or on the artwork. The scene draws its glass, or else it gets a fill as dark
// as what surrounds it.
ActionButton {
    property color fill: T.shade
    readonly property real round: T.pill
    ground: fill
    airy: !text && (active || !fill.a)
    ring: T.focusWidth
}
