import Sillage 1.0
import QtQuick
import QtQuick.Layouts

RowLayout {
    id: control
    property real sliderWidth: 94
    // Let the slider take the remaining width and keep its handle in view.
    property bool stretched: false
    property int volume: n.demo ? n.demoPlayer.volume : player.state.volume
    property int last: 65
    readonly property bool usable: n.canPlay && player.supports(Source.VolumeControl) && volume >= 0
    // What the user asks for, until the source has had the time to answer. It is -1 otherwise.
    property real aim: -1
    // The level that the source received last.
    property int asked: -1
    readonly property int level: Math.max(0, aim < 0 ? volume : Math.round(aim))
    // Another output has a level of its own.
    readonly property string output: player.state.id
    onOutputChanged: aim = -1
    spacing: T.gap

    function change(to) {
        aim = asked = to;
        settling.restart();
        n.cmd(Source.Volume, to);
    }
    function turn(change) {
        if (aim < 0)
            asked = volume;
        aim = Math.max(0, Math.min(100, (aim < 0 ? volume : aim) + change));
        settling.restart();
        if (!pace.running)
            send();
    }
    function send() {
        if (!usable || aim < 0 || level === asked)
            return;
        asked = level;
        n.cmd(Source.Volume, level);
        pace.start();
    }
    // A wheel turns faster than a source can follow.
    Timer {
        id: pace
        interval: 100
        onTriggered: control.send()
    }
    Timer {
        id: settling
        interval: 1000
        onTriggered: control.aim = -1
    }
    WheelHandler {
        enabled: control.usable
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: event => {
            // Fingers on a touchpad go further than a wheel, so each step of theirs is smaller. See
            // WheelScroll for the phase.
            const fingers = (event.phase ?? Qt.NoScrollPhase) !== Qt.NoScrollPhase;
            // Up is louder, also when the content follows the fingers.
            control.turn(event.angleDelta.y / 120 * (fingers ? 2 : 5) * (event.inverted ? -1 : 1));
        }
    }
    ActionButton {
        objectName: "volumeButton"
        glyph: control.level > 0 ? "volume-2" : "volume-x"
        enabled: control.usable
        hint: qsTr("Mute or restore volume")
        onClicked: {
            if (control.level > 0)
                control.last = control.level;
            control.change(control.level > 0 ? 0 : control.last);
        }
    }
    Scrub {
        objectName: "volumeSlider"
        Layout.preferredWidth: control.sliderWidth
        Layout.fillWidth: control.stretched
        anchored: true
        enabled: control.usable
        to: 100
        stepSize: 5
        Accessible.name: qsTr("Volume")
        value: control.level
        onCommit: number => control.change(number)
    }
}
