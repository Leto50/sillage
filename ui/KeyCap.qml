import QtQuick

// A key of the keyboard, beside what it does.
Rectangle {
    property alias text: name.text
    implicitWidth: name.implicitWidth + 14
    implicitHeight: name.implicitHeight + 4
    radius: 5
    color: "transparent"
    border.width: T.border
    border.color: T.hair
    LabelText {
        id: name
        anchors.centerIn: parent
        font.pixelSize: T.small
        font.weight: Font.Medium
    }
}
