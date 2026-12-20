import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The surface that the playlist dialogs share.
Popup {
    id: dialog
    property string title: ""
    property string subtitle: ""
    default property alias content: body.data
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min((parent?.width ?? 0) - T.margin, 420)
    modal: true
    focus: true
    padding: T.pad * 1.5
    Overlay.modal: Rectangle {
        color: T.scrim
    }
    background: Rectangle {
        color: T.surface
        radius: T.immersive ? T.radius * 1.5 : T.popupRadius
        border.color: T.line
        border.width: T.border
    }
    contentItem: ColumnLayout {
        id: body
        spacing: T.gap
        LabelText {
            Layout.fillWidth: true
            text: dialog.title
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            maximumLineCount: 2
            font.pixelSize: T.heading
            font.bold: true
        }
        LabelText {
            Layout.fillWidth: true
            visible: !!text
            text: dialog.subtitle
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            maximumLineCount: 4
            color: T.dim
        }
    }
    enter: Transition {
        enabled: T.fast > 0
        NumberAnimation {
            property: "opacity"
            from: 0
            to: 1
            duration: T.fast
            easing.type: T.curve
        }
    }
    exit: Transition {
        enabled: T.fast > 0
        NumberAnimation {
            property: "opacity"
            from: 1
            to: 0
            duration: T.fast
            easing.type: T.curve
        }
    }
}
