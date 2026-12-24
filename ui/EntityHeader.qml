import QtQuick
import QtQuick.Controls

// The top of an album, a playlist, an artist or a song: its picture, its name, what is known about
// it, and what can be done with it.
Item {
    id: header
    property QtObject colors: T
    required property var entry
    readonly property bool round: entry.kind === "artist"
    property Component facts
    property Component actions
    // Between what is known and the buttons.
    property int lift: T.tight ? 11 : 17
    readonly property int gap: T.tight ? 18 : 30
    // A very narrow page keeps room for its buttons.
    readonly property int cover: Math.round(Math.max(Math.min(T.tight ? 98 : 165, width * 0.4),
        Math.min(T.tight ? 135 : 252, width * 0.207)))
    readonly property real nameSize: T.tight ? 29 : Math.max(34, Math.min(53, cover * 0.224))
    // A long name is smaller, so that it seldom needs a third line.
    readonly property int titleSize: Math.round(nameSize * (words.width > 0 && measure.advanceWidth > words.width * 1.9 ? 0.7 : 1))
    implicitHeight: Math.max(cover, words.height)

    TextMetrics {
        id: measure
        text: header.entry.title || ""
        font.family: T.family
        font.pixelSize: header.nameSize
        font.weight: Font.Bold
    }
    // A click shows the picture as large as the window allows.
    AbstractButton {
        id: face
        objectName: "featuredCover"
        // How far the large picture took this one away.
        readonly property real gone: coverZoom.away && coverZoom.origin === face ? coverZoom.progress : -1
        y: header.height - height
        width: header.cover
        height: width
        padding: 0
        focusPolicy: Qt.TabFocus
        enabled: portrait.cover?.picture.status === Image.Ready
        Accessible.name: qsTr("Enlarge the picture")
        onClicked: coverZoom.show(face, header.entry.art, header.round)
        // A key that stays down counts once. It may have closed the picture just before.
        Keys.onReturnPressed: event => enter(event)
        Keys.onEnterPressed: event => enter(event)
        function enter(event) {
            if (!event.isAutoRepeat)
                clicked();
        }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        Halo {
            y: 8
            width: parent.width
            height: parent.height
            cover: portrait.cover
            blur: 12
            radius: header.round ? width / 2 : T.cardRadius
            shade: "#000000"
            opacity: 0.2 * (1 - Math.max(0, face.gone))
        }
        Portrait {
            id: portrait
            anchors.fill: parent
            radiant: true
            pixels: 512
            colors: header.colors
            name: header.entry.title || ""
            art: header.entry.art || ""
            round: header.round
            opacity: face.gone < 0 ? 1 : 0
            zoom: face.hovered && T.fullMotion ? 1.03 : 1
            Behavior on zoom {
                enabled: T.fullMotion
                NumberAnimation {
                    duration: T.slow
                    easing.type: T.curve
                }
            }
        }
        Rectangle {
            anchors.fill: parent
            visible: face.visualFocus
            color: "transparent"
            radius: header.round ? width / 2 : T.cardRadius
            border.width: T.focusWidth
            border.color: header.colors.focusRing
        }
    }
    Column {
        id: words
        objectName: "featuredDetails"
        x: header.cover + header.gap
        y: header.height - height
        width: header.width - x
        LabelText {
            width: parent.width
            text: T.kind(header.entry.kind).toUpperCase()
            color: header.colors.text
            font.pixelSize: T.tight ? 10 : 12
            font.weight: Font.Bold
            font.letterSpacing: T.tight ? 1.24 : 1.55
        }
        Item {
            readonly property real nameEnd: (T.tight ? 5 : 10) + name.lineCount * name.lineHeight
            width: parent.width
            height: nameEnd + (T.tight ? 7 : 16) + (version.text ? version.height + 2 : 0)
            LabelText {
                id: name
                // A fixed line height leaves the text where the taller natural line puts it.
                y: Math.round((T.tight ? 5 : 10) - header.titleSize * 0.13)
                width: parent.width
                text: header.entry.title || ""
                textFormat: Text.PlainText
                color: header.colors.text
                wrapMode: Text.Wrap
                maximumLineCount: 3
                verticalAlignment: Text.AlignTop
                font.pixelSize: header.titleSize
                font.weight: Font.Bold
                font.letterSpacing: header.titleSize * -0.043
                lineHeightMode: Text.FixedHeight
                lineHeight: Math.round(header.titleSize * 1.1)
            }
            LabelText {
                id: version
                objectName: "featuredVersion"
                visible: !!text
                y: parent.nameEnd + (T.tight ? 2 : 6)
                width: parent.width
                text: T.version(header.entry)
                textFormat: Text.PlainText
                color: header.colors.text
                opacity: 0.78
                font.pixelSize: Math.round(header.nameSize * 0.44)
                font.weight: Font.Medium
                font.letterSpacing: -0.3
            }
        }
        Loader {
            width: parent.width
            sourceComponent: header.facts
        }
        Item {
            width: 1
            height: header.lift
        }
        Loader {
            width: parent.width
            sourceComponent: header.actions
        }
    }
}
