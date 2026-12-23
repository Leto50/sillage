import QtQuick

// What the right panel says when it has nothing to list. While nothing plays, that is the wave of
// the app between its ribbons. Otherwise a quiet icon and the reason.
Item {
    id: rest
    property string glyph: ""
    property string title: ""
    property string text: ""
    // A smaller mark in the panel of a small window.
    property bool small: false
    // Buttons below the text.
    default property alias actions: extra.data
    readonly property bool asleep: !glyph

    Loader {
        active: rest.asleep && rest.visible
        width: rest.width + (rest.small ? 36 : 45)
        height: width * 170 / 310
        x: (rest.width - width) / 2
        y: Math.round((rest.height - height) / 2 - (rest.small ? 44 : 55))
        opacity: 0.4
        sourceComponent: Ribbons {}
    }
    Column {
        width: parent.width
        // A little above the middle, where the eye looks for it.
        y: Math.round((parent.height - height - (rest.small ? 32 : 57)) / 2)
        spacing: 7
        Rectangle {
            id: mark
            visible: rest.asleep
            anchors.horizontalCenter: parent.horizontalCenter
            width: rest.small ? 55 : 69
            height: width
            radius: rest.small ? 17 : 22
            readonly property bool pale: T.pageLuminance > 0
            gradient: Gradient {
                GradientStop { position: 0; color: mark.pale ? Qt.rgba(1, 1, 1, 0.8) : Qt.alpha(T.text, 0.1) }
                GradientStop { position: 1; color: mark.pale ? Qt.rgba(1, 1, 1, 0.45) : Qt.alpha(T.text, 0.05) }
            }
            border.width: T.border
            border.color: T.hair
            Repeater {
                // Where each bar starts, and its length, in a square of 64.
                model: [[30, 5], [20, 24], [12, 40], [23, 18], [28, 8]]
                Rectangle {
                    required property var modelData
                    required property int index
                    readonly property real unit: 44 / 64
                    x: mark.width / 2 + ((index - 2) * 10 - 2) * unit
                    y: mark.height / 2 + (modelData[0] - 34) * unit
                    width: 4 * unit
                    height: (modelData[1] + 4) * unit
                    radius: width / 2
                    antialiasing: true
                    color: T.text
                }
            }
        }
        Glyph {
            visible: !rest.asleep
            anchors.horizontalCenter: parent.horizontalCenter
            glyph: rest.glyph
            size: 31
            color: T.dim
        }
        Item {
            width: 1
            height: rest.asleep ? 5 : 1
        }
        LabelText {
            visible: !!rest.title
            width: parent.width
            text: rest.title
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            font.pixelSize: 17
            font.weight: T.semibold
            font.letterSpacing: -0.3
        }
        LabelText {
            visible: !!rest.text
            width: parent.width
            text: rest.text
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            color: T.dim
            font.pixelSize: rest.title ? 13 : T.body
        }
        Column {
            id: extra
            anchors.horizontalCenter: parent.horizontalCenter
            topPadding: T.gap
        }
    }
}
