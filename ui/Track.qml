import QtQuick
import QtQuick.Layouts

Rectangle {
    id: r
    required property var entry
    property int number: 0
    property bool current: false
    property bool compact: false
    signal clicked
    signal menuRequested
    height: T.track
    radius: T.radius
    color: mouse.containsMouse ? T.hover : current ? T.hover : "transparent"
    Behavior on color {
        enabled: T.fast > 0
        ColorAnimation {
            duration: T.fast
            easing.type: T.curve
        }
    }
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: T.gap
        anchors.rightMargin: T.gap
        spacing: T.gap
        LabelText {
            visible: number > 0
            Layout.preferredWidth: T.pad * 1.5
            text: number
            color: T.dim
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: T.small
        }
        Cover {
            width: T.row
            art: r.entry.art || ""
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0
            LabelText {
                Layout.fillWidth: true
                text: r.entry.title || "Sans titre"
                color: r.current ? T.accent : T.text
                font.weight: Font.DemiBold
                font.pixelSize: r.compact ? T.small : T.body
            }
            LabelText {
                Layout.fillWidth: true
                text: r.entry.artist || T.kind(r.entry.kind)
                font.pixelSize: T.small
                color: T.dim
            }
        }
        LabelText {
            visible: !compact
            text: r.entry.kind === "track" ? T.clock(r.entry.duration) : T.kind(r.entry.kind)
            font.pixelSize: T.small
            color: T.dim
        }
    }
    MouseArea {
        id: mouse
        enabled: n.canPlay || (n.canBrowse && r.entry.kind !== "track")
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        acceptedButtons: compact ? Qt.LeftButton : Qt.LeftButton | Qt.RightButton
        onClicked: event => event.button === Qt.RightButton ? r.menuRequested() : r.clicked()
    }
}
