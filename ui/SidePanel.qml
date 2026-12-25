import QtQuick
import QtQuick.Layouts

// The queue or the lyrics, below the song that plays. It has a column of its own beside the page,
// or floats over it in a small window.
ColumnSurface {
    id: side
    // From 0 beside the page to 1 over it.
    property real lift: 0
    // What it shows leaves this much of it free at both ends.
    property int above: 0
    property int below: 0
    // Between that room and the page beside it.
    property int pageGap: T.gap
    readonly property bool floating: lift > 0.5
    readonly property int inset: floating || T.tight ? 14 : T.pad + 4
    radius: 13 * lift

    MouseArea {
        // Consume input over the empty areas of the panel, too.
        anchors.fill: parent
        acceptedButtons: Qt.AllButtons
        onWheel: wheel => wheel.accepted = true
    }
    Item {
        objectName: "panelContent"
        anchors.fill: parent
        anchors.topMargin: side.above
        anchors.bottomMargin: side.below
        enabled: n.panel
        LabelText {
            id: heading
            // Beside the page, on the line of its toolbar.
            height: side.floating ? 48 : 2 * (side.pageGap + T.gap) + T.row + 4 * T.border
            x: side.inset
            width: Math.min(implicitWidth, close.x - x - (sleep.visible ? sleep.width + T.apart : 0))
            text: n.lyricsPanel ? qsTr("Lyrics") : "File d’attente"
            font.pixelSize: 19
            font.weight: T.semibold
            font.letterSpacing: -0.4
        }
        // Beside the title: the button that opened the queue was at the other end of this line, and a
        // second click there must not change the playback.
        SleepButton {
            id: sleep
            objectName: "panelStopAfterCurrent"
            anchors.left: heading.right
            anchors.leftMargin: T.apart
            anchors.verticalCenter: heading.verticalCenter
            visible: offered && !n.lyricsPanel && !!n.now.key
        }
        PanelButton {
            id: close
            objectName: "closeRightPanel"
            anchors.right: parent.right
            // The icon ends where the rows do.
            anchors.rightMargin: side.inset - (width - size) / 2
            anchors.verticalCenter: heading.verticalCenter
            glyph: "x"
            size: 19
            hint: "Fermer le panneau"
            onClicked: n.panel = false
        }
        PanelSong {
            id: song
            x: side.inset
            y: heading.height + (side.floating ? 1 : T.gap - 4)
            width: parent.width - 2 * side.inset
            visible: !!n.now.title
            analysed: !n.lyricsPanel
        }
        Rectangle {
            id: rule
            x: side.inset
            y: song.visible ? song.y + song.height + (side.floating ? 11 : T.pad) : heading.height
            width: parent.width - 2 * side.inset
            height: T.border
            visible: song.visible
            color: T.hair
        }
        StackLayout {
            anchors.fill: parent
            anchors.topMargin: rule.y + rule.height
            currentIndex: n.lyricsPanel ? 1 : 0
            QueuePanel {
                inset: side.inset
                floating: side.floating
                open: side.below > 0
            }
            LyricsPanel {
                inset: side.inset
                floating: side.floating
            }
        }
    }
    Rectangle {
        anchors.fill: parent
        visible: side.lift > 0
        opacity: side.lift
        radius: side.radius
        color: "transparent"
        border.width: T.border
        border.color: T.hair
    }
}
