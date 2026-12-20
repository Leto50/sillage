import Sillage 1.0
import QtQuick
import QtQuick.Layouts

ColumnLayout {
    spacing: T.gap
    LabelText {
        text: qsTr("Now playing")
        font.weight: Font.DemiBold
        color: T.dim
        Layout.topMargin: T.pad
    }
    Track {
        visible: !!n.now.title
        Layout.fillWidth: true
        Layout.preferredHeight: T.track
        entry: n.now
        compact: true
        current: true
        onClicked: n.cmd(Source.Toggle)
    }
    MusicalFacts {
        visible: !!n.now.title && (!!summary || !!note)
        Layout.fillWidth: true
    }
    LabelText {
        text: n.stopsAfterCurrent ? qsTr("Stops after this track") : qsTr("Up next")
        font.weight: Font.DemiBold
        color: T.dim
        Layout.topMargin: T.pad
    }
    ListView {
        id: queueList
        objectName: "queueList"
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        model: n.next
        // The source lists a part of a long queue. Ask for more before the user reaches its end.
        function extend() {
            if (!visible)
                return;
            forceLayout();
            if (contentY > originY && contentHeight + originY - contentY < 4 * height)
                n.listMore(false);
        }
        onContentYChanged: Qt.callLater(extend)
        onCountChanged: Qt.callLater(extend)
        onVisibleChanged: if (visible)
            Qt.callLater(extend);
        else
            n.listLess();
        ThemeScrollAnchor {
            view: queueList
            cellHeight: T.track
        }
        QueueMover {
            id: reorder
            objectName: "queueMover"
            view: queueList
            rowHeight: T.track
            row: Track {
                entry: reorder.entry
                number: 1 // Keeps the column where the handle stands.
                compact: true
                lifted: true
            }
        }
        delegate: Track {
            id: row
            required property var modelData
            required property int index
            readonly property int rowTop: 0
            readonly property Item target: row
            readonly property QueueSlide slide: QueueSlide {
                mover: reorder
                index: row.index
            }
            transform: slide
            opacity: modelData.id && reorder.held === modelData.id ? 0 : 1
            width: ListView.view.width
            entry: modelData
            number: (entry.index >= 0 ? entry.index : index) + 1 + slide.steps
            compact: true
            upcoming: true
            onClicked: n.playQueued(entry)
        }
        LabelText {
            visible: parent.count === 0
            width: parent.width
            text: qsTr("No upcoming tracks")
            color: T.dim
        }
    }
}
