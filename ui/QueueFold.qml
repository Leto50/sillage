import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Names the earlier entries of a queue and folds them away. The sign on the right says so.
AbstractButton {
    id: fold
    text: qsTr("Previous tracks")
    focusPolicy: Qt.TabFocus
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()
    Accessible.name: qsTr("Hide previous tracks")
    contentItem: RowLayout {
        // The columns of the rows below: durations, then actions.
        spacing: 0
        LabelText {
            Layout.fillWidth: true
            text: fold.text
            font.weight: Font.DemiBold
        }
        LabelText {
            objectName: "queueEarlierCount"
            Layout.rightMargin: T.gap / 2
            text: n.earlierCount === 1 ? qsTr("1 track") : qsTr("%1 tracks").arg(n.earlierCount)
            color: fold.hovered ? T.text : T.dim
        }
        Item {
            implicitWidth: T.row
            implicitHeight: T.row
            Image {
                anchors.centerIn: parent
                source: "../assets/icons/chevron-up.svg"
                sourceSize: Qt.size(T.icon, T.icon)
                opacity: fold.hovered ? 1 : 0.72
            }
        }
    }
    background: Rectangle {
        x: -T.gap
        width: parent.width + T.gap
        height: parent.height
        radius: T.radius
        color: "transparent"
        border.width: fold.visualFocus ? T.border * 2 : 0
        border.color: T.focusRing
    }
    HoverHandler { cursorShape: Qt.PointingHandCursor }
}
