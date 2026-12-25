import QtQuick
import QtQuick.Controls

// The song that plays, in the player. Its cover leads to the album, or to the page of the song when
// the source does not know the album.
Item {
    id: song
    property int coverRadius: T.radius
    property int button: T.row
    readonly property bool waiting: player.state.waiting
    readonly property var details: n.withMediaDetails(n.now)
    readonly property bool recorded: n.canBrowse && !!details.album?.key
    readonly property string subject: n.now.key || ""
    onSubjectChanged: if (visible && T.fast)
        arrival.restart()

    MediaContext { entry: n.now }
    Cover {
        id: cover
        // The words need the room of a narrow player more.
        visible: song.width >= 190
        width: song.height
        anchors.verticalCenter: parent.verticalCenter
        corner: song.coverRadius
        art: n.now.art || ""
        MouseArea {
            objectName: "dockCover"
            anchors.fill: parent
            enabled: song.recorded || title.enabled
            cursorShape: Qt.PointingHandCursor
            onClicked: song.recorded ? n.openLink(song.details.album, song.details) : n.showTrack(song.details)
        }
    }
    Column {
        id: words
        anchors.verticalCenter: parent.verticalCenter
        x: cover.visible ? cover.width + T.gap + 4 : 0
        width: actions.x - x - (actions.width > 0 ? T.gap : 0)
        NumberAnimation on opacity {
            id: arrival
            running: false
            from: 0.4
            to: 1
            duration: T.slow || T.fast
        }
        SongTitle {
            id: title
            objectName: "dockTitle"
            width: Math.min(implicitWidth, parent.width)
            entry: song.waiting ? ({}) : n.now
            text: song.waiting ? player.state.pending ? "Lecture en attente" : qsTr("Connecting to this computer…")
                : n.now.title || "Aucune lecture"
            font.pixelSize: T.body + 2
            font.letterSpacing: -0.2
        }
        MediaCredits {
            width: parent.width
            entry: song.waiting ? ({}) : song.details
            fallback: song.waiting ? qsTr("Starting the audio output")
                : (player.state.local ? qsTr("This computer") : player.state.device)
                    || (n.canOutput ? qsTr("Choose an audio output") : sourceSession.status)
            fontSize: T.body
            showAlbum: width >= 170
        }
    }
    Row {
        id: actions
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        spacing: T.apart
        ActionButton {
            objectName: "dockFavorite"
            readonly property var preference: n.preference(n.now, false)
            readonly property bool liked: preference === true
            implicitWidth: song.button
            visible: song.width >= 220 && n.hasFavorites && preference !== undefined
            enabled: n.canSetPreference(n.now, false)
            glyph: liked ? "heart-filled" : "heart"
            tint: liked ? T.mark : T.text
            hint: liked ? qsTr("Remove from favorites") : qsTr("Add to favorites")
            onClicked: n.setPreference(n.now, false, !liked)
        }
        ActionButton {
            id: overflow
            objectName: "mediaOverflow"
            implicitWidth: song.button
            visible: mediaMenu.available(n.now)
            glyph: "ellipsis"
            hint: qsTr("Media actions")
            onClicked: mediaMenu.showFor(n.now, overflow)
        }
    }
}
