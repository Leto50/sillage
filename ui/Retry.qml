import QtQuick

// Says that something did not come from the source, and asks for it again.
Row {
    id: retry
    property QtObject colors: T
    property alias text: words.text
    signal clicked
    spacing: T.gap
    LabelText {
        id: words
        objectName: "failureText"
        anchors.verticalCenter: parent.verticalCenter
        width: Math.min(implicitWidth, retry.width - button.width - retry.spacing)
        text: qsTr("The source did not answer.")
        color: retry.colors.dim
    }
    ActionButton {
        id: button
        objectName: "retry"
        colors: retry.colors
        text: qsTr("Try again")
        tint: retry.colors.mark
        onClicked: retry.clicked()
    }
}
