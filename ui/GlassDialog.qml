import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A question in the middle of the window, on glass. What lies behind is dimmed.
Popup {
    id: dialog
    property string title: ""
    property string lead: ""
    // As wide as the dialog may be.
    property int breadth: 420
    // Whether the keyboard opened it, and still has it.
    property bool keyed: false
    default property alias content: body.data
    // The buttons, at the right end of the last line.
    property alias answers: foot.data
    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min((parent?.width ?? 0) - 40, breadth)
    modal: true
    focus: true
    padding: 24
    Overlay.modal: Rectangle {
        color: T.scrim
    }
    Overlay.onPressed: keyed = false
    onAboutToShow: keyed = win.openMenu?.keyed ?? win.activeFocusItem?.visualFocus ?? false
    onClosed: clicks.resume(keyed)
    background: PopupGlass {
        radius: 20
        veil: T.scrim.a
    }
    contentItem: ColumnLayout {
        spacing: 0
        PointHandler {
            acceptedButtons: Qt.AllButtons
            onActiveChanged: if (active)
                dialog.keyed = false
        }
        LabelText {
            Layout.fillWidth: true
            text: dialog.title
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            maximumLineCount: 2
            font.pixelSize: T.shelfTitle
            font.bold: true
            font.letterSpacing: -0.65
        }
        LabelText {
            Layout.fillWidth: true
            Layout.topMargin: 5
            visible: !!text
            text: dialog.lead
            textFormat: Text.PlainText
            wrapMode: Text.Wrap
            maximumLineCount: 4
            lineHeight: 1.1
            color: T.dim
        }
        ColumnLayout {
            id: body
            Layout.fillWidth: true
            spacing: 0
        }
        Row {
            id: foot
            Layout.alignment: Qt.AlignRight
            Layout.topMargin: 22
            spacing: 10
        }
    }
    enter: Fade {}
    exit: Fade {
        from: 1
        to: 0
    }
}
