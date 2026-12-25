import QtQuick

// The subjects of one tab of the settings, one below the other. Every part of a tab takes the inks of
// what holds it, because the page below changes with the music.
Column {
    property QtObject colors: parent?.colors ?? T
    spacing: width < 760 ? 26 : T.compact ? 28 : 34
}
