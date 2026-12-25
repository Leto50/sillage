import QtQuick
import QtQuick.Layouts

RowLayout {
    id: control
    property real sliderWidth: 94
    // Let the slider take the remaining width and keep its handle in view.
    property bool stretched: false
    readonly property VolumeState volume: n.volume
    spacing: T.gap

    WheelHandler {
        enabled: control.volume.usable
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: event => {
            // Fingers on a touchpad go further than a wheel, so each step of theirs is smaller. See
            // WheelScroll for the phase.
            const fingers = (event.phase ?? Qt.NoScrollPhase) !== Qt.NoScrollPhase;
            // Up is louder, also when the content follows the fingers.
            control.volume.turn(event.angleDelta.y / 120 * (fingers ? 2 : 5) * (event.inverted ? -1 : 1));
        }
    }
    ActionButton {
        objectName: "volumeButton"
        glyph: control.volume.level > 0 ? "volume-2" : "volume-x"
        enabled: control.volume.usable
        hint: qsTr("Mute or restore volume (M)")
        onClicked: control.volume.mute()
    }
    Scrub {
        objectName: "volumeSlider"
        Layout.preferredWidth: control.sliderWidth
        Layout.fillWidth: control.stretched
        anchored: true
        enabled: control.volume.usable
        to: 100
        stepSize: 5
        Accessible.name: qsTr("Volume")
        value: control.volume.level
        onCommit: number => control.volume.change(number)
    }
}
