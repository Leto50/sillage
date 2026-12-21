import QtQuick
import QtQuick.Controls

Button {
    id: link
    property QtObject colors: T
    property color tint: link.colors.dim
    property string label: text
    property int lines: 1
    readonly property bool mediaTarget: true
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true
    padding: 0
    horizontalPadding: 0
    implicitWidth: Math.ceil(implicitContentWidth + leftPadding + rightPadding)
    Accessible.name: label
    Accessible.role: Accessible.Link
    font.family: T.family
    font.pixelSize: T.small
    font.underline: hovered || activeFocus
    contentItem: LabelText {
        text: link.text
        textFormat: Text.PlainText
        font: link.font
        wrapMode: link.lines > 1 ? Text.Wrap : Text.NoWrap
        maximumLineCount: link.lines
        color: link.hovered || link.activeFocus ? link.colors.accent : link.tint
    }
    background: Rectangle {
        color: "transparent"
        border.width: link.visualFocus ? T.border : 0
        border.color: link.colors.focusRing
        radius: T.radius
    }
    HoverHandler {
        cursorShape: Qt.PointingHandCursor
    }
    ToolTip.visible: hovered && contentItem.truncated
    ToolTip.text: label
    ToolTip.delay: T.tooltipDelay
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()
}
