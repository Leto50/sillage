import QtQuick

// The button over a picture that opens the menu of what the picture stands for.
CoverButton {
    id: overflow
    objectName: "mediaOverflow"
    required property var entry
    property var place: null
    // The pointer or the keyboard is on the card around it.
    property bool revealed: true
    visible: mediaMenu.available(entry) && (revealed || activeFocus)
    glyph: "ellipsis"
    hint: qsTr("Media actions")
    onClicked: mediaMenu.showFor(entry, overflow, null, place)
}
