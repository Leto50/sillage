import QtQuick
import QtQuick.Controls

// The result closest to a search: its picture, its name and the button that plays it.
Control {
    id: card
    objectName: "topMatch"
    property QtObject colors: T
    required property var entry
    // Little room, so the picture and the name are smaller.
    property bool small: false
    readonly property bool mediaTarget: true
    readonly property bool person: entry.kind === "artist"
    readonly property bool revealed: hover.hovered || context.focusWithin
    signal clicked

    implicitHeight: small ? 104 : 218
    padding: 0
    focusPolicy: Qt.TabFocus
    Accessible.role: entry.kind === "track" ? Accessible.Button : Accessible.Link
    Accessible.name: T.named(entry)
    Accessible.description: T.kind(entry.kind)
    Accessible.onPressAction: card.clicked()
    Keys.onReturnPressed: card.clicked()
    Keys.onEnterPressed: card.clicked()
    Keys.onSpacePressed: card.clicked()
    Keys.forwardTo: [context]
    HoverHandler {
        id: hover
        cursorShape: Qt.PointingHandCursor
    }
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: card.clicked()
        // The second press of a double click would pause a song that the first one started.
        onDoubleClicked: {}
    }
    MediaContext {
        id: context
        entry: card.entry
    }
    Portrait {
        id: face
        anchors.verticalCenter: parent.verticalCenter
        width: card.small ? 92 : 176
        height: width
        colors: card.colors
        round: card.person
        name: card.entry.title || ""
        art: card.entry.art || ""
        zoom: hover.hovered && T.fullMotion ? 1.03 : 1
        Behavior on zoom {
            enabled: T.fullMotion
            NumberAnimation {
                duration: T.slow
                easing.type: T.curve
            }
        }
    }
    Rectangle {
        anchors.fill: face
        visible: card.visualFocus
        color: "transparent"
        radius: card.person ? width / 2 : T.cardRadius
        border.width: T.focusWidth
        border.color: card.colors.focusRing
    }
    TextMetrics {
        id: measure
        text: card.entry.title || ""
        font.family: T.family
        font.pixelSize: name.full
        font.weight: Font.Bold
    }
    Column {
        id: words
        anchors.left: face.right
        anchors.leftMargin: card.small ? 18 : 26
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        LabelText {
            width: parent.width
            text: T.kind(card.entry.kind).toUpperCase()
            color: card.colors.text
            font.pixelSize: T.tight ? 10 : 12
            font.weight: Font.Bold
            font.letterSpacing: T.tight ? 1.24 : 1.55
        }
        Item {
            width: 1
            height: card.small ? 1 : 3
        }
        LabelText {
            id: name
            objectName: "topMatchTitle"
            readonly property int full: card.small ? 25 : 36
            // A long name is smaller, so that two lines are enough for most.
            readonly property int size: Math.round(full * (words.width > 0 && measure.advanceWidth > words.width * 1.7 ? 0.72 : 1))
            width: parent.width
            text: card.entry.title || ""
            textFormat: Text.PlainText
            color: card.colors.text
            wrapMode: Text.Wrap
            maximumLineCount: card.small ? 1 : 2
            font.pixelSize: size
            font.weight: Font.Bold
            font.letterSpacing: size * -0.043
            lineHeight: 0.86
        }
        MediaCredits {
            visible: !card.person
            width: parent.width
            colors: card.colors
            entry: card.entry
            version: T.version(card.entry)
            fontSize: T.body
        }
        Item {
            width: 1
            height: card.small ? 7 : 14
        }
        EntityActions {
            width: parent.width
            colors: card.colors
            entry: card.entry
            canShuffle: false
            menu: card.revealed
        }
    }
}
