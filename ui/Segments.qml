import QtQuick
import QtQuick.Controls

// A few choices side by side in one capsule. One of them is on.
Item {
    id: segments
    property QtObject colors: T
    // Each one has a `value` and a `text`.
    property var choices: []
    property string current: ""
    // Starts the object name of every choice.
    property string prefix: "segment-"
    // What the choices are about, when no title says it to assistive tools.
    property string label: ""
    // What a note near them says about the current choice, for assistive tools.
    property string note: ""
    // For an option among others on a line.
    property bool low: T.tight
    // The choices come closer together when the page leaves them less than this.
    property real room: Infinity
    property int created: 0
    readonly property real words: {
        let sum = 0;
        for (let index = 0; created > 0 && index < buttons.count; ++index)
            sum += Math.ceil(buttons.itemAt(index)?.implicitContentWidth ?? 0) + row.spacing;
        return sum;
    }
    readonly property int inset: Math.max(5, Math.min(low ? 13 : 17,
        Math.floor((room - 6 - words) / (2 * Math.max(1, buttons.count)))))
    readonly property bool pale: T.pageLuminance > 0
    // The keyboard made the choice, so it may want to stay there.
    signal chosen(string value, bool byKey)
    implicitWidth: row.width + 6
    implicitHeight: low ? 36 : 40

    function focusOn(value) {
        for (let index = 0; index < buttons.count; ++index) {
            const button = buttons.itemAt(index);
            if (button.modelData.value === value)
                button.forceActiveFocus(Qt.TabFocusReason);
        }
    }

    Rectangle {
        anchors.fill: parent
        radius: height / 2
        border.width: T.border
        border.color: segments.colors.hair
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.rgba(1, 1, 1, segments.pale ? 0.62 : 0.075) }
            GradientStop { position: 1; color: Qt.rgba(1, 1, 1, segments.pale ? 0.5 : 0.035) }
        }
    }
    Row {
        id: row
        x: 3
        y: 3
        spacing: 1
        Repeater {
            id: buttons
            model: segments.choices
            onItemAdded: ++segments.created
            delegate: ActionButton {
                id: button
                required property var modelData
                objectName: segments.prefix + modelData.value
                colors: segments.colors
                width: Math.ceil(implicitContentWidth) + 2 * segments.inset
                height: segments.height - 6
                text: modelData.text
                active: segments.current === modelData.value
                // For assistive tools, as in `Toggle`.
                checkable: true
                checked: active
                onToggled: Qt.callLater(agree)
                function agree() {
                    checked = Qt.binding(() => active);
                }
                palette.brightText: tint
                tint: active || hovered ? colors.text : colors.dim
                font.pixelSize: T.tight ? 13 : T.body
                font.weight: active ? T.semibold : Font.Medium
                Accessible.role: Accessible.RadioButton
                Accessible.name: segments.label ? segments.label + ", " + text : text
                Accessible.description: active ? segments.note : ""
                Accessible.onToggleAction: clicked()
                onClicked: segments.chosen(modelData.value, visualFocus)
                background: Rectangle {
                    radius: height / 2
                    color: !button.active ? "transparent" : segments.pale ? "#ffffff" : segments.colors.lit
                    border.width: button.visualFocus ? T.focusWidth : button.active ? T.border : 0
                    border.color: button.visualFocus ? button.colors.focusRing
                        : Qt.alpha(segments.colors.text, segments.pale ? 0.1 : 0.07)
                }
            }
        }
    }
}
