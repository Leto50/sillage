import QtQuick

MouseArea {
    id: context
    required property var entry
    anchors.fill: parent
    z: 1
    enabled: mediaMenu.available(entry)
    acceptedButtons: Qt.RightButton
    onClicked: mouse => mediaMenu.showFor(entry, context, Qt.point(mouse.x, mouse.y))
}
