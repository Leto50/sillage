import QtQuick
import QtQuick.Controls

Button {
    id: b
    property string glyph: ""
    property bool active: false
    property bool primary: false
    property bool playback: false
    property bool pill: false
    property bool alignLeft: false
    property string hint: ""
    property int size: T.icon
    property int cursor: Qt.PointingHandCursor
    property color tint: playback ? T.bg : primary ? T.ink : active ? T.mark : T.text
    implicitHeight: T.row
    implicitWidth: text ? implicitContentWidth + T.pad * 2 : T.row
    padding: 0
    leftPadding: alignLeft ? T.gap : 0
    display: text ? AbstractButton.TextBesideIcon : AbstractButton.IconOnly
    spacing: T.gap
    icon.source: glyph ? "../assets/icons/" + glyph + ".svg" : ""
    icon.width: size
    icon.height: size
    icon.color: tint
    font.family: T.family
    font.pixelSize: T.body
    font.weight: primary || playback ? Font.Bold : Font.Medium
    palette.buttonText: tint
    Component.onCompleted: if (alignLeft)
        contentItem.alignment = Qt.AlignLeft | Qt.AlignVCenter
    background: Rectangle {
        radius: b.pill ? T.pill : T.radius
        // Over the artwork the colour of the icon is enough to show that a button is on.
        color: T.immersive ? (b.primary ? T.accent : b.hovered ? T.hover : b.pill ? T.shade : "transparent")
            : b.playback ? (b.hovered ? Qt.tint(T.text, Qt.alpha(T.bg, 0.10)) : T.text)
            : b.primary ? (b.hovered ? Qt.tint(T.accent, Qt.alpha(T.ink, 0.08)) : T.accent)
            : b.active ? (b.hovered ? T.hover : T.selected)
            : b.hovered ? T.glassHover : b.pill ? T.shade : "transparent"
        border.width: b.visualFocus ? T.focusWidth : b.pill && !b.primary && !b.playback && !T.immersive ? T.border : 0
        border.color: b.visualFocus ? (b.playback ? T.bg : b.primary ? T.ink : T.focusRing) : T.immersive ? T.line : T.hairline
        Behavior on color {
            enabled: T.fast > 0
            ColorAnimation {
                duration: T.fast
                easing.type: T.curve
            }
        }
    }
    scale: down ? T.pressScale : 1
    Behavior on scale {
        enabled: T.fast > 0
        NumberAnimation {
            duration: T.fast
            easing.type: T.curve
        }
    }
    opacity: enabled ? 1 : T.muted
    ToolTip.visible: hovered && hint !== ""
    ToolTip.text: hint
    ToolTip.delay: T.tooltipDelay
    Accessible.name: hint || text
    HoverHandler {
        enabled: b.enabled
        cursorShape: b.cursor
    }
}
