import QtQuick
import QtQuick.Controls

Button {
    id: link
    property color tint: T.dim
    property string label: text
    property bool actionable: true
    property int lines: 1
    readonly property bool mediaTarget: actionable
    focusPolicy: actionable ? Qt.StrongFocus : Qt.NoFocus
    hoverEnabled: actionable
    padding: 0
    implicitWidth: Math.ceil(implicitContentWidth + leftPadding + rightPadding)
    Accessible.name: label
    Accessible.role: actionable ? Accessible.Link : Accessible.StaticText
    font.family: T.family
    font.pixelSize: T.small
    font.underline: actionable && (hovered || activeFocus)
    contentItem: LabelText {
        text: link.text
        textFormat: Text.PlainText
        font: link.font
        wrapMode: link.lines > 1 ? Text.Wrap : Text.NoWrap
        maximumLineCount: link.lines
        color: link.actionable && (link.hovered || link.activeFocus) ? T.accent : link.tint
    }
    background: Rectangle {
        color: "transparent"
        border.width: link.visualFocus ? T.border : 0
        border.color: T.focusRing
        radius: T.radius
    }
    HoverHandler {
        enabled: link.actionable
        cursorShape: Qt.PointingHandCursor
    }
    ToolTip.visible: hovered && contentItem.truncated
    ToolTip.text: label
    ToolTip.delay: T.tooltipDelay
    Keys.onReturnPressed: if (actionable) clicked()
    Keys.onEnterPressed: if (actionable) clicked()
}
