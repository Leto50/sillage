import QtQuick

// The switch that stops the playback after the current track. Not every output can stop by itself.
PanelButton {
    readonly property bool offered: n.stopsAfterCurrent !== undefined
    visible: offered
    enabled: n.canStopAfterCurrent
    glyph: "moon-z"
    active: n.stopsAfterCurrent === true
    hint: active ? qsTr("Keep playing after this track") : qsTr("Stop after this track")
    onClicked: n.stopAfterCurrent(!active)
}
