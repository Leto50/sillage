import QtQuick

MouseArea {
    id: context
    required property var entry
    anchors.fill: parent
    z: 1
    enabled: mediaMenu.available(entry)
    acceptedButtons: Qt.RightButton
    // Keep the cursor of the link or control underneath the context area.
    cursorShape: undefined
    onClicked: mouse => mediaMenu.showFor(entry, context, Qt.point(mouse.x, mouse.y))
}
