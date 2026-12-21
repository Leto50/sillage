import QtQuick
import QtQuick.Layouts

// A titled block of a detail page.
Rectangle {
    id: card
    property string title
    property bool framed: true
    default property alias content: body.data
    Layout.fillWidth: true
    implicitHeight: body.implicitHeight + 2 * T.pad
    radius: T.radius * 1.6
    color: framed ? Qt.alpha(T.surface, 0.72) : "transparent"
    border.color: T.line
    border.width: framed ? T.border : 0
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
