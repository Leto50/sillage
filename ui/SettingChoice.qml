import QtQuick

// A labelled row of exclusive options. `options` holds [value, text] pairs.
Flow {
    id: choice
    required property string label
    required property string key
    required property var options
    required property var value
    signal picked(var value)
    spacing: T.gap
    LabelText {
        width: Math.min(choice.width, Math.max(168, implicitWidth))
        height: Math.max(T.row, implicitHeight)
        wrapMode: Text.Wrap
        text: choice.label
    }
    Repeater {
        model: choice.options
        ActionButton {
            id: option
            required property var modelData
            objectName: choice.key + "-" + modelData[0]
            width: Math.min(implicitWidth, choice.width)
            text: modelData[1]
            active: choice.value === modelData[0]
            glyph: active ? "check" : ""
            implicitWidth: Math.max(implicitContentWidth + T.pad * 2, labelSize.advanceWidth + T.icon + T.gap + T.pad * 2)
            TextMetrics { id: labelSize; font: option.font; text: option.text }
            Accessible.name: choice.label + " " + text
            onClicked: choice.picked(modelData[0])
        }
    }
}
