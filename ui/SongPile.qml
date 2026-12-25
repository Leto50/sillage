import QtQuick

// The cover of a song. Several songs show two of them, one behind the other.
Item {
    id: pile
    property var songs: []
    property int size: 40
    property int corner: 7
    readonly property int step: songs.length > 1 ? Math.round(size * 0.16) : 0
    width: size
    height: size

    component Side: Cover {
        width: pile.size - pile.step
        corner: pile.corner
        outline: Qt.alpha(T.dusk ? "#ffffff" : "#000000", T.dusk ? 0.17 : 0.11)
    }
    Side {
        visible: pile.step > 0
        x: pile.step
        opacity: 0.5
        art: pile.songs[1]?.art || ""
    }
    Side {
        y: pile.step
        art: pile.songs[0]?.art || ""
    }
}
