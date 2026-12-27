import QtQuick
import QtQuick.Controls

// Exclusive choices, each with a drawing of its result. All of them share one width, so that the
// rows of a page line up.
Grid {
    id: choices
    property QtObject colors: parent?.colors ?? T
    // Each one has a `value`, a `text` and the `look` that its drawing takes.
    property var options: []
    property string current: ""
    // What the choices are about, for assistive tools, and the start of their object names.
    required property string label
    required property string prefix
    property Component drawing: Component {
        WindowSketch {}
    }
    readonly property real cell: Math.floor((width - (columns - 1) * columnSpacing) / columns)
    signal chosen(string value)
    width: parent ? parent.width : 0
    columns: 4
    columnSpacing: T.cardSpacing
    rowSpacing: 14

    Repeater {
        model: choices.options
        delegate: AbstractButton {
            id: choice
            required property var modelData
            readonly property bool active: choices.current === modelData.value
            objectName: choices.prefix + modelData.value
            width: choices.cell
            height: picture.height + 9 + caption.height
            hoverEnabled: true
            focusPolicy: Qt.TabFocus
            text: modelData.text
            // For assistive tools, as in `Toggle`.
            checkable: true
            checked: active
            onToggled: Qt.callLater(agree)
            function agree() {
                checked = Qt.binding(() => active);
            }
            Accessible.role: Accessible.RadioButton
            Accessible.name: choices.label + ", " + text
            Accessible.onToggleAction: clicked()
            Keys.onReturnPressed: clicked()
            Keys.onEnterPressed: clicked()
            onClicked: choices.chosen(modelData.value)
            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }
            Loader {
                id: picture
                width: parent.width
                sourceComponent: choices.drawing
                Binding {
                    target: picture.item
                    property: "look"
                    value: choice.modelData.look
                }
            }
            // A ring around the drawing, with a faint halo when it is the current choice.
            Rectangle {
                anchors.fill: picture
                anchors.margins: -5
                visible: choice.active || choice.visualFocus
                radius: 17
                color: "transparent"
                border.width: 5
                border.color: Qt.alpha(choice.visualFocus ? choices.colors.focusRing : T.fill, 0.2)
            }
            Rectangle {
                readonly property int reach: choice.active || choice.visualFocus ? 2 : 1
                anchors.fill: picture
                anchors.margins: -reach
                radius: 12 + reach
                color: "transparent"
                border.width: reach
                border.color: choice.visualFocus ? choices.colors.focusRing : choice.active ? T.fill : choice.hovered ? choices.colors.dim : choices.colors.hair
            }
            LabelText {
                id: caption
                anchors.top: picture.bottom
                anchors.topMargin: 9
                width: parent.width
                text: choice.text
                wrapMode: Text.Wrap
                maximumLineCount: 2
                color: choice.active ? choices.colors.text : choices.colors.dim
                font.weight: choice.active ? T.semibold : Font.Medium
                ToolTip.visible: choice.hovered && truncated
                ToolTip.text: text
                ToolTip.delay: T.tooltipDelay
            }
        }
    }
}
