import QtQuick
import QtQuick.Controls

// One line of a menu: its words after an icon, if any, then a short note or a check mark on the right.
MenuItem {
    id: choice
    property string glyph: ""
    // A choice that makes no sense here leaves no line. One that is not ready stays, but dimmed.
    property bool offered: true
    property bool ready: true
    property bool danger: false
    // The choice that is in use.
    property bool on: false
    property string note: ""
    readonly property int inset: 11
    readonly property bool lit: enabled && (hovered || down || visualFocus || highlighted && !!menu?.keyed)

    visible: offered
    enabled: offered && ready
    // The arrow keys pass over what cannot be chosen.
    activeFocusOnTab: enabled
    implicitHeight: 36
    height: offered ? implicitHeight : 0
    padding: 0
    Accessible.checkable: on
    Accessible.checked: on
    Accessible.description: note
    // The pointer takes over from the keyboard.
    onTriggered: if (hovered && menu)
        menu.keyed = false
    // The key that opened the menu can still be down. It chooses nothing until it is pressed again.
    Keys.onPressed: event => held(event)
    Keys.onReleased: event => held(event)
    function held(event) {
        event.accepted = event.isAutoRepeat
            && [Qt.Key_Return, Qt.Key_Enter, Qt.Key_Space].includes(event.key);
    }
    HoverHandler {
        enabled: choice.enabled
        cursorShape: Qt.PointingHandCursor
    }
    contentItem: Item {
        opacity: choice.enabled ? 1 : T.muted
        Glyph {
            id: face
            x: choice.inset
            anchors.verticalCenter: parent.verticalCenter
            glyph: choice.glyph
            size: 17
            color: choice.danger ? T.danger : choice.on ? T.mark : T.dim
        }
        LabelText {
            anchors.left: choice.glyph ? face.right : parent.left
            anchors.leftMargin: choice.glyph ? 12 : choice.inset
            anchors.right: aside.left
            anchors.rightMargin: aside.width > 0 ? 12 : 0
            anchors.verticalCenter: parent.verticalCenter
            text: choice.text
            textFormat: Text.PlainText
            color: choice.danger ? T.danger : T.text
            font.weight: Font.Medium
        }
        Row {
            id: aside
            anchors.right: parent.right
            anchors.rightMargin: choice.inset
            anchors.verticalCenter: parent.verticalCenter
            LabelText {
                visible: !!text
                text: choice.note
                color: T.dim
                font.pixelSize: T.small
            }
            Glyph {
                visible: choice.on && !choice.note
                glyph: "check"
                size: 17
                color: T.mark
            }
        }
    }
    background: Rectangle {
        // The corners of the menu, less its padding.
        radius: T.popupRadius - 7
        color: choice.lit ? T.lit : "transparent"
        border.width: choice.visualFocus ? T.border : 0
        border.color: T.focusRing
    }
}
