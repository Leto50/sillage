import QtQuick
import QtQuick.Controls

Slider {
    id: s
    padding: 0
    implicitHeight: T.pad
    implicitWidth: T.dock
    signal commit(real number)
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    onPressedChanged: if (!pressed)
        commit(Math.round(value))
    background: Rectangle {
        height: s.hovered || s.pressed ? T.sliderWidth * 1.5 : T.sliderWidth
        y: (parent.height - height) / 2
        radius: height
        color: T.line
        Rectangle {
            height: parent.height
            width: parent.width * s.visualPosition
            color: s.hovered ? T.accent : T.text
            radius: height
        }
    }
    handle: Rectangle {
        color: T.text
        width: T.small
        height: width
        radius: width
        x: (s.width - width) * s.visualPosition
        y: (s.height - height) / 2
        opacity: s.hovered || s.pressed || s.visualFocus ? 1 : 0
        border.color: T.focusRing
        border.width: s.visualFocus ? 2 : 0
        Behavior on opacity {
            enabled: T.fast > 0
            NumberAnimation {
                duration: T.fast
                easing.type: T.curve
            }
        }
    }
}
