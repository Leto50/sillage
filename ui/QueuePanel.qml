import QtQuick

// The upcoming songs in the right panel.
Item {
    id: panel
    // From the edge of the panel to the covers.
    required property int inset
    property bool floating: false
    // Nothing marks the end of the list, where a fixed player starts.
    property bool open: false

    SongColumns {
        id: places
        width: queueList.width
        form: SongColumns.Queue
    }
    // Where the music comes from, and the place of the song there. The name leads back to the song.
    Item {
        id: from
        x: panel.inset
        width: queueList.x + places.timeX + places.time - x
        height: visible ? T.row : 0
        visible: !!n.originName
        MediaLink {
            id: origin
            objectName: "panelOrigin"
            anchors.verticalCenter: parent.verticalCenter
            // It is closer to the songs than to the line above them.
            anchors.verticalCenterOffset: 4
            width: Math.min(implicitWidth, parent.width - (place.visible ? place.width + T.gap : 0))
            enabled: !!n.originPage
            text: n.originName
            label: qsTr("From %1").arg(text)
            font.pixelSize: 13
            onClicked: n.showPlaying()
        }
        LabelText {
            id: place
            objectName: "panelPlace"
            anchors.right: parent.right
            anchors.verticalCenter: origin.verticalCenter
            visible: n.originPlace > 0
            text: qsTr("%1 of %2").arg(n.originPlace).arg(n.originSize)
            color: T.dim
            font.pixelSize: 13
        }
    }
    Row {
        id: halt
        visible: n.stopsAfterCurrent === true
        x: panel.inset
        y: from.height
        height: visible ? T.row + T.gap : 0
        spacing: T.gap
        Glyph {
            anchors.verticalCenter: parent.verticalCenter
            glyph: "moon-z"
            size: 15
        }
        LabelText {
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("Stops after this track")
            font.weight: Font.Medium
        }
    }
    ListView {
        id: queueList
        objectName: "queueList"
        // The rows light up a little beyond their covers.
        anchors.fill: parent
        anchors.leftMargin: panel.inset - places.pad
        anchors.rightMargin: panel.inset - places.pad
        anchors.topMargin: from.height + halt.height
        topMargin: from.visible || halt.visible ? 0 : T.gap + 2
        bottomMargin: T.gap + 2
        clip: true
        keyNavigationEnabled: false
        // The row before the first one that shows has to exist for the keyboard.
        displayMarginBeginning: 1
        currentIndex: -1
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
            cellHeight: places.height
        }
        FocusReveal {
            view: queueList
            bare: true
        }
        QueueMover {
            id: reorder
            objectName: "queueMover"
            view: queueList
            rowHeight: places.height
            row: QueueRow {
                entry: reorder.entry
                columns: places
                lifted: true
            }
        }
        delegate: QueueRow {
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
            opacity: modelData.id && reorder.held === modelData.id ? 0
                : panel.open && !revealed ? T.whole(row, queueList, slide.y) : 1
            width: ListView.view.width
            entry: modelData
            columns: places
            onClicked: n.playQueued(entry)
        }
    }
    PanelRest {
        objectName: "queueRest"
        anchors.fill: parent
        anchors.leftMargin: panel.inset
        anchors.rightMargin: panel.inset
        visible: queueList.count === 0
        small: panel.floating
        glyph: n.now.title ? "audio-lines" : ""
        title: n.now.title ? "" : qsTr("The queue is empty")
        text: n.now.title ? qsTr("No upcoming tracks") : ""
    }
}
