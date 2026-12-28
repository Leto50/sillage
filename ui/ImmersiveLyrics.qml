import QtQuick
import QtQuick.Layouts

// The lyrics on the fullscreen scene.
ColumnLayout {
    id: words
    property alias typeSize: list.typeSize
    property alias pointing: list.pointing
    readonly property alias absence: list.absence
    objectName: "immersiveLyrics"
    spacing: T.gap
    LabelText {
        Layout.fillWidth: true
        visible: !!text
        leftPadding: T.margin * 0.75
        text: list.notice
        wrapMode: Text.Wrap
        color: "white"
        font.pixelSize: T.small
    }
    LyricsList {
        id: list
        objectName: "immersiveLines"
        immersive: true
        Layout.fillWidth: true
        Layout.fillHeight: true
    }
    ActionButton {
        objectName: "immersiveFollow"
        visible: list.away
        Layout.alignment: Qt.AlignHCenter
        pill: true
        glyph: "locate-fixed"
        text: qsTr("Back to current line")
        onClicked: list.resume()
    }
}
