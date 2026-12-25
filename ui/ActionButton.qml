import QtQuick
import QtQuick.Controls

Button {
    id: b
    property QtObject colors: T
    property string glyph: ""
    property bool active: false
    property bool primary: false
    // A main button that loses something.
    property bool danger: false
    property bool pill: false
    property bool alignLeft: false
    property string hint: ""
    property int size: T.icon
    property int cursor: Qt.PointingHandCursor
    // Tab reaches a button. A click does not leave the focus on it.
    focusPolicy: Qt.TabFocus
    // The pointer lights it, even when the theme of the desktop asks for no such effect.
    hoverEnabled: true
    readonly property color fill: danger ? T.danger : T.fill
    readonly property color onFill: danger ? T.onDanger : T.onFill
    property color tint: primary ? onFill : active ? b.colors.mark : b.colors.text
    // What lies under the icon at rest. Over the artwork the colour of the icon is enough to show that
    // a button is on.
    property color ground: primary ? fill : active && !T.immersive ? colors.selection
        : pill ? colors.shade : Qt.alpha(colors.text, 0)
    // The pointer lays a veil of this ink over it.
    property color ink: primary ? onFill : colors.text
    readonly property color paint: hovered ? T.veiled(ground, ink) : ground
    // The surface behind an icon alone is round. Some air around it keeps two of them apart.
    property bool airy: !text && !primary && !pill
    readonly property int air: airy ? Math.max(0, Math.min(2, Math.floor((width - size) / 2))) : 0
    property int ring: T.immersive ? T.border : T.focusWidth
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
    font.weight: primary ? Font.Bold : Font.Medium
    palette.buttonText: tint
    Component.onCompleted: if (alignLeft)
        contentItem.alignment = Qt.AlignLeft | Qt.AlignVCenter
    background: Rectangle {
        readonly property real side: Math.min(b.width, b.height) - 2 * b.air
        x: (b.width - width) / 2
        y: (b.height - height) / 2
        width: b.airy ? side : b.width
        height: b.airy ? side : b.height
        radius: T.pill
        color: b.paint
        border.width: b.visualFocus ? b.ring
            : b.pill && !b.primary && !T.immersive && !b.active ? T.border : 0
        border.color: b.visualFocus ? (b.primary ? b.onFill : b.colors.focusRing) : b.colors.line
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
    // Return presses a button as Space does.
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()
    HoverHandler {
        enabled: b.enabled
        cursorShape: b.cursor
    }
}
