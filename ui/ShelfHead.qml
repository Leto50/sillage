import QtQuick

// The name of a section, and the way to what it does not show.
Item {
    id: head
    property QtObject colors: T
    property alias text: name.text
    property bool more: false
    // How high the first line of what follows lies below the name.
    readonly property int space: T.tight ? 8 : 12
    signal opened
    implicitHeight: Math.max(T.tight ? 27 : 32, name.implicitHeight) + space
    LabelText {
        id: name
        width: Math.min(implicitWidth, parent.width - (link.visible ? link.width + T.pad : 0))
        height: parent.height - head.space
        color: head.colors.text
        textFormat: Text.PlainText
        font.pixelSize: T.shelfTitle
        font.bold: true
        font.letterSpacing: -0.65
    }
    MediaLink {
        id: link
        objectName: "seeAll"
        visible: head.more
        anchors.right: parent.right
        anchors.verticalCenter: name.verticalCenter
        colors: head.colors
        tint: head.colors.mark
        text: qsTr("See all")
        label: head.text + ", " + text
        font.pixelSize: T.cardCredit
        font.weight: Font.Medium
        onClicked: head.opened()
    }
}
