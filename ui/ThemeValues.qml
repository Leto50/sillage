import QtQuick
import QtQuick.Controls

// The font and the colours of the theme, which can be replaced one by one. A field shows the value
// in use, and says nothing of its own until it is typed in.
Column {
    id: values
    property QtObject colors: parent?.colors ?? T
    property bool open: false
    spacing: 8

    AbstractButton {
        id: fold
        objectName: "themeValues"
        implicitHeight: 36
        text: qsTr("Font and colors")
        focusPolicy: Qt.TabFocus
        Accessible.role: Accessible.Button
        Accessible.description: values.open ? qsTr("Open") : qsTr("Closed")
        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()
        onClicked: values.open = !values.open
        HoverHandler {
            cursorShape: Qt.PointingHandCursor
        }
        contentItem: Row {
            spacing: 8
            Glyph {
                anchors.verticalCenter: parent.verticalCenter
                glyph: "chevron-right"
                color: values.colors.text
                size: 16
                rotation: values.open ? 90 : 0
                Behavior on rotation {
                    enabled: T.fullMotion
                    NumberAnimation {
                        duration: T.fast
                        easing.type: T.curve
                    }
                }
            }
            LabelText {
                anchors.verticalCenter: parent.verticalCenter
                text: fold.text
                color: values.colors.text
                font.weight: Font.Medium
            }
        }
        leftInset: -8
        rightInset: -10
        background: Rectangle {
            color: "transparent"
            radius: T.radius
            border.width: fold.visualFocus ? T.focusWidth : 0
            border.color: values.colors.focusRing
        }
    }

    component Value: Item {
        id: value
        required property string label
        required property string key
        readonly property bool painted: key !== "font"
        readonly property bool replaced: systemApp.overrides.includes(key)
        readonly property int aside: 126
        width: fields.cell
        height: 36
        function apply() {
            systemApp.setPreference(key, entry.text.trim());
            entry.clear();
        }
        LabelText {
            width: value.aside
            anchors.verticalCenter: parent.verticalCenter
            text: value.label
            color: values.colors.text
        }
        Field {
            id: entry
            colors: values.colors
            objectName: "input-" + value.key
            x: value.aside + 12
            width: parent.width - x
            height: parent.height
            leftPadding: value.painted ? 34 : 11
            rightPadding: change.visible ? change.width + 4 : 11
            font.pixelSize: 13
            placeholderText: String(T.theme[value.key])
            Accessible.name: value.label
            maximumLength: 80
            onAccepted: value.apply()
            Rectangle {
                x: 11
                anchors.verticalCenter: parent.verticalCenter
                visible: value.painted
                width: 15
                height: width
                radius: 4
                color: value.painted ? T.theme[value.key] : "transparent"
                border.width: T.border
                border.color: Qt.rgba(0.53, 0.53, 0.53, 0.4)
            }
            // Takes what was typed. In an empty field, goes back to the value of the theme.
            ActionButton {
                id: change
                colors: values.colors
                objectName: "apply-" + value.key
                anchors.right: parent.right
                anchors.rightMargin: 3
                anchors.verticalCenter: parent.verticalCenter
                visible: !!entry.text.trim() || value.replaced
                implicitWidth: 30
                implicitHeight: 30
                glyph: entry.text.trim() ? "check" : "rotate-ccw"
                size: 15
                tint: entry.text.trim() ? colors.mark : hovered ? colors.text : colors.dim
                hint: entry.text.trim() ? qsTr("Apply") : qsTr("Use the value of the theme")
                onClicked: value.apply()
            }
        }
    }
    Grid {
        id: fields
        visible: values.open
        readonly property real cell: Math.floor((width - (columns - 1) * columnSpacing) / columns)
        width: Math.min(values.width, 720)
        columns: width < 560 ? 1 : 2
        columnSpacing: 26
        rowSpacing: 12
        Value { label: qsTr("Font"); key: "font" }
        Value { label: qsTr("Background"); key: "background" }
        Value { label: qsTr("Columns"); key: "sidebar" }
        Value { label: qsTr("Player"); key: "surface" }
        Value { label: qsTr("Text"); key: "text" }
        Value { label: qsTr("Accent"); key: "accent" }
        Value { label: qsTr("Reflection"); key: "reflection" }
    }
}
