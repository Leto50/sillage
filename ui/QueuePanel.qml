import Sillage 1.0
import QtQuick
import QtQuick.Layouts

// The fullscreen scene already presents the current track, so only upcoming tracks appear there.
ColumnLayout {
    id: panel
    property bool immersive: false
    // False once the pointer has rested long enough to hide.
    property bool pointing: true
    spacing: immersive ? T.pad : T.gap
    LabelText {
        visible: !panel.immersive
        text: qsTr("Now playing")
        font.bold: true
        Layout.topMargin: T.pad
    }
    Track {
        visible: !panel.immersive && !!n.now.title
        Layout.fillWidth: true
        Layout.preferredHeight: T.track
        entry: n.now
        compact: true
        current: true
        onClicked: n.cmd(Source.Toggle)
    }
    MusicalFacts {
        visible: !panel.immersive && !!n.now.title && (!!summary || !!note)
        Layout.fillWidth: true
    }
    LabelText {
        text: qsTr("Up next")
        font.bold: true
        font.pixelSize: panel.immersive ? T.heading + 6 : T.body
        Layout.leftMargin: panel.immersive ? T.margin * 0.75 : 0
        Layout.topMargin: panel.immersive ? 0 : T.pad
    }
    ListView {
        id: queueList
        objectName: panel.immersive ? "immersiveQueue" : "queueList"
        Layout.fillWidth: true
        Layout.fillHeight: true
        // Keep the menu of a row near its title on wide screens.
        Layout.maximumWidth: panel.immersive ? T.track * 10 : Number.POSITIVE_INFINITY
        clip: true
        model: n.next
        // Later tracks recede like later lyrics, until the reader points at the list.
        property real depth: panel.immersive && !(overRows.hovered && panel.pointing) ? 0.5 : 0
        Behavior on depth {
            NumberAnimation {
                duration: T.slow || T.fast
                easing.type: T.curve
            }
        }
        HoverHandler { id: overRows }
        ThemeScrollAnchor {
            view: queueList
            cellHeight: T.track
        }
        delegate: Track {
            required property var modelData
            required property int index
            width: ListView.view.width
            entry: modelData
            number: panel.immersive ? 0 : entry.index >= 0 ? entry.index + 1 : index + 1
            compact: true
            upcoming: true
            immersive: panel.immersive
            pointing: panel.pointing
            opacity: {
                if (!immersive || revealActions || visualFocus)
                    return 1;
                const top = y - queueList.contentY;
                const edge = 1 + 2 * Math.min(top, queueList.height - top - height) / height;
                return Math.max(0, Math.min(1, edge)) * (1 - queueList.depth * Math.max(0, top) / queueList.height);
            }
            onClicked: n.playUpcoming(entry)
        }
        LabelText {
            visible: parent.count === 0
            width: parent.width
            leftPadding: panel.immersive ? T.margin * 0.75 : 0
            text: qsTr("No upcoming tracks")
            color: T.dim
        }
    }
}
