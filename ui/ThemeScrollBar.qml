import QtQuick
import QtQuick.Controls

ScrollBar {
    id: bar
    property QtObject colors: T
    contentItem: Rectangle {
        implicitWidth: T.sliderWidth + 2
        implicitHeight: implicitWidth
        radius: width / 2
        color: bar.pressed ? bar.colors.text : bar.colors.dim
        opacity: bar.policy === ScrollBar.AlwaysOn || (bar.active && bar.size < 1) ? 0.75 : 0
        Behavior on opacity {
            enabled: T.fast > 0
            NumberAnimation {
                duration: T.fast
                easing.type: T.curve
            }
        }
    }
}
