import QtQuick
import QtQuick.Controls

// Something that is on or off. It shows what is stored, so a click only asks for the change.
AbstractButton {
    id: toggle
    property QtObject colors: parent?.colors ?? T
    property bool on: false
    required property string label
    implicitWidth: 42
    implicitHeight: 37
    hoverEnabled: true
    focusPolicy: Qt.TabFocus
    opacity: enabled ? 1 : T.muted
    // Qt tells assistive tools the state of `checked`, and changes it with each click. It agrees with the
    // setting again once the click is over, so that one click is told once.
    checkable: true
    checked: on
    onToggled: Qt.callLater(agree)
    function agree() {
        checked = Qt.binding(() => on);
    }
    Accessible.role: Accessible.CheckBox
    Accessible.name: label
    // The note of the line that it stands on.
    Accessible.description: parent?.note ?? ""
    Accessible.onToggleAction: clicked()
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()
    HoverHandler {
        enabled: toggle.enabled
        cursorShape: Qt.PointingHandCursor
    }
    background: Item {
        Rectangle {
            id: track
            anchors.centerIn: parent
            width: parent.width
            height: 25
            radius: height / 2
            color: toggle.on ? T.fill : toggle.colors.groove
            Behavior on color {
                enabled: T.fast > 0
                ColorAnimation {
                    duration: T.fast
                    easing.type: T.curve
                }
            }
            Rectangle {
                x: toggle.on ? parent.width - width - 3 : 3
                y: 3
                width: 19
                height: width
                radius: width / 2
                color: "#ffffff"
                // Keeps its shape on a white accent, too.
                border.width: T.border
                border.color: Qt.rgba(0, 0, 0, 0.16)
                Behavior on x {
                    enabled: T.fast > 0
                    NumberAnimation {
                        duration: T.fast
                        easing.type: T.curve
                    }
                }
            }
        }
        Rectangle {
            anchors.fill: track
            anchors.margins: -4
            visible: toggle.visualFocus
            radius: height / 2
            color: "transparent"
            border.width: T.focusWidth
            border.color: toggle.colors.focusRing
        }
    }
}
