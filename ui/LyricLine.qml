import QtQuick

// One lyric line. Lyrics are data and always render as plain text.
Item {
    id: line
    required property var modelData
    required property int index
    property bool sung: false
    property bool past: false
    property bool dimmed: false
    property bool seekable: false
    property bool focused: false
    readonly property bool timed: modelData.start >= 0
    readonly property bool canSeek: seekable && timed
    signal seek
    implicitHeight: modelData.text || modelData.gap ? label.implicitHeight + T.gap : T.gap
    Accessible.role: canSeek ? Accessible.Button : Accessible.StaticText
    Accessible.name: modelData.gap ? qsTr("Instrumental") : modelData.text
    Accessible.description: canSeek ? qsTr("Play from this line") : ""
    Rectangle {
        anchors.fill: parent
        radius: T.radius
        color: hover.hovered && line.canSeek ? T.hover : "transparent"
        border.width: line.focused ? T.border : 0
        border.color: T.focusRing
    }
    Text {
        id: label
        x: T.gap
        y: T.gap / 2
        width: parent.width - 2 * T.gap
        text: line.modelData.gap ? "• • •" : line.modelData.text
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
        font.family: T.family
        font.pixelSize: line.modelData.secondary ? T.body : T.body + 4
        font.italic: line.modelData.secondary
        font.weight: Font.DemiBold
        color: line.sung || !line.dimmed ? T.text : T.dim
        opacity: !line.dimmed || line.sung ? 1 : line.past ? 0.45 : 0.7
        transformOrigin: Item.Left
        scale: line.sung && T.fullMotion ? 1.04 : 1
        Behavior on color {
            enabled: T.slow > 0
            ColorAnimation {
                duration: T.slow
                easing.type: T.curve
            }
        }
        Behavior on opacity {
            enabled: T.slow > 0
            NumberAnimation {
                duration: T.slow
                easing.type: T.curve
            }
        }
        Behavior on scale {
            enabled: T.slow > 0
            NumberAnimation {
                duration: T.slow
                easing.type: T.curve
            }
        }
    }
    HoverHandler {
        id: hover
        enabled: line.canSeek
        cursorShape: Qt.PointingHandCursor
    }
    TapHandler {
        enabled: line.canSeek
        onTapped: line.seek()
    }
}
