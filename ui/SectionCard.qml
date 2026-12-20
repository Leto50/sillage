import QtQuick
import QtQuick.Layouts

// A titled block of a detail page.
Rectangle {
    id: card
    property string title
    default property alias content: body.data
    Layout.fillWidth: true
    implicitHeight: body.implicitHeight + 2 * T.pad
    radius: T.radius * 1.6
    color: Qt.alpha(T.surface, 0.72)
    border.color: T.hairline
    border.width: T.border
    ColumnLayout {
        id: body
        x: T.pad
        y: T.pad
        width: card.width - 2 * T.pad
        spacing: T.pad
        LabelText {
            visible: !!card.title
            Layout.fillWidth: true
            text: card.title
            font.pixelSize: T.heading
            font.bold: true
            Accessible.role: Accessible.Heading
        }
    }
}
