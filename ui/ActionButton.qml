import QtQuick
import QtQuick.Controls

Button {
    id: b
    property string glyph: ""
    property bool active: false
    property bool primary: false
    property bool pill: false
    property bool overArt: false
    property bool navigation: false
    property bool alignLeft: false
    property string hint: ""
    property int size: T.icon
    property int cursor: Qt.PointingHandCursor
    property color tint: primary ? T.ink : active ? T.mark : T.text
    implicitHeight: T.row
    implicitWidth: text ? implicitContentWidth + T.pad * 2 : T.row
    padding: 0
    leftPadding: alignLeft ? T.gap : 0
    display: text ? AbstractButton.TextBesideIcon : AbstractButton.IconOnly
    spacing: T.gap
    icon.source: glyph ? "../assets/icons/" + glyph + ".svg" : ""
    icon.width: size
    icon.height: size
    icon.color: navigation ? (active ? T.mark : hovered ? T.text : T.dim) : tint
    font.family: T.family
    font.pixelSize: T.body
    font.weight: primary || navigation && active ? Font.Bold : Font.Medium
    palette.buttonText: navigation ? T.text : tint
    Component.onCompleted: if (alignLeft)
        contentItem.alignment = Qt.AlignLeft | Qt.AlignVCenter
    background: Rectangle {
        radius: b.pill || b.overArt ? T.pill : T.radius
        // Over the artwork the colour of the icon is enough to show that a button is on.
        color: b.overArt ? (b.hovered ? T.surface : T.overlay)
            : b.primary ? (b.hovered && !T.immersive ? Qt.tint(T.accent, Qt.alpha(T.ink, 0.1)) : T.accent)
            : b.active && !T.immersive ? T.selection
            : b.hovered ? T.hover : b.pill ? T.shade : "transparent"
        border.width: b.visualFocus ? (T.immersive ? T.border : T.focusWidth)
            : b.pill && !b.primary && !T.immersive && !b.active ? T.border : 0
        border.color: b.visualFocus ? (b.primary ? T.ink : T.focusRing) : T.line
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
