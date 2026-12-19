import QtQuick
import QtQuick.Layouts

// One quiet line that names a part of the queue: what it is on the left, where its music
// comes from and how much there is on the right.
RowLayout {
    id: head
    required property string title
    property bool strong: true
    // How much of the origin of the music, and of the place in it, this line shows.
    property real details: 1
    spacing: T.gap * 0.7
    LabelText {
        objectName: "queueTitle"
        text: head.title
        color: head.strong ? T.text : T.dim
        font.weight: Font.DemiBold
    }
    Item {
        // A long origin never touches the title.
        Layout.fillWidth: true
        Layout.minimumWidth: T.margin
    }
    MediaLink {
        objectName: "queueOrigin"
        Layout.maximumWidth: implicitWidth
        Layout.fillWidth: true
        visible: !!n.origin.title && head.details > 0
        opacity: head.details
        enabled: n.browsable(n.origin)
        text: n.origin.title
        label: qsTr("From %1").arg(text)
        font.pixelSize: T.body
        onClicked: n.open(n.origin)
    }
    LabelText {
        visible: !!n.origin.title && head.details > 0
        opacity: head.details
        text: "·"
        color: T.dim
    }
    LabelText {
        objectName: "queuePlace"
        // In the column of the durations below, beside the one of the actions.
        Layout.rightMargin: T.row + T.gap / 2
        visible: head.details > 0
        opacity: head.details
        text: n.originPlace ? qsTr("%1 of %2").arg(n.originPlace).arg(n.originSize)
            : n.upcomingCount === 1 ? qsTr("1 track") : qsTr("%1 tracks").arg(n.upcomingCount)
        color: T.dim
    }
}
