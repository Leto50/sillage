import Sillage 1.0
import QtQuick
import QtQuick.Layouts

RowLayout {
    id: control
    property real sliderWidth: 94
    // Let the slider take the remaining width and keep its handle in view.
    property bool stretched: false
    property int volume: n.demo ? n.volume : player.state.volume
    property int last: 65
    spacing: T.gap
    ActionButton {
        objectName: "volumeButton"
        glyph: control.volume > 0 ? "volume-2" : "volume-x"
        enabled: n.canPlay && player.supports(Source.VolumeControl) && control.volume >= 0
        hint: qsTr("Mute or restore volume")
        onClicked: {
            if (control.volume > 0)
                control.last = control.volume;
            n.cmd(Source.Volume, control.volume > 0 ? 0 : control.last);
        }
    }
    Scrub {
        objectName: "volumeSlider"
        Layout.preferredWidth: control.sliderWidth
        Layout.fillWidth: control.stretched
        anchored: control.stretched
        enabled: n.canPlay && player.supports(Source.VolumeControl) && control.volume >= 0
        to: 100
        stepSize: 5
        Accessible.name: qsTr("Volume")
        value: Math.max(0, control.volume)
        onCommit: number => n.cmd(Source.Volume, number)
    }
}
