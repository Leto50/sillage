import QtQuick

// The light of the playing cover behind a fixed player. It comes from the edge of the window and is
// gone before the page, so that the player needs neither a surface nor a border of its own.
ShaderEffect {
    // The colours at both ends.
    required property var tones
    property color start: tones.left
    property color end: tones.right
    // Off for colours that already change softly.
    property bool drifts: true
    property real falling: T.playerTop ? 1 : 0
    fragmentShader: "qrc:/shaders/wash.frag.qsb"
    component Drift: ColorAnimation { duration: T.slow || T.fast }
    Behavior on start {
        enabled: drifts && T.fast > 0 && !systemApp.updatingTheme
        Drift {}
    }
    Behavior on end {
        enabled: drifts && T.fast > 0 && !systemApp.updatingTheme
        Drift {}
    }
}
