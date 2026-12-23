import QtQuick

// An upcoming song in the queue of the right panel. Under the pointer it can be removed and moved.
SongRow {
    id: row
    // The copy under the pointer while a row changes places.
    property bool lifted: false
    readonly property bool movable: entry.movable === true
    readonly property bool gripped: lifted || movable && revealed
    credited: true
    paged: false
    timed: !gripped
    background: Rectangle {
        radius: T.radius
        color: row.lifted ? T.surface : row.revealed ? T.lit : "transparent"
        border.width: row.visualFocus ? T.focusWidth : row.lifted ? T.border : 0
        border.color: row.visualFocus ? T.focusRing : T.hair
        Behavior on color {
            enabled: T.fast > 0
            ColorAnimation {
                duration: T.fast
                easing.type: T.curve
            }
        }
    }
    Accessible.description: movable ? qsTr("Alt+Up and Alt+Down move this track in the queue") : ""
    Keys.onPressed: event => {
        const steps = event.key === Qt.Key_Up ? -1 : event.key === Qt.Key_Down ? 1 : 0;
        if (!steps || !movable || event.modifiers !== Qt.AltModifier)
            return;
        event.accepted = true;
        n.stepUpcoming(entry, steps);
    }

    ActionButton {
        id: remove
        objectName: "removeUpcoming"
        property bool mediaTarget: true
        width: T.icon + T.border * 6
        height: width
        // On the corner of the cover.
        x: row.columns.coverX + 2 - width / 2
        y: (row.height - row.columns.cover) / 2 + 2 - height / 2
        visible: n.canRemove(row.entry) && (row.revealed || activeFocus)
        focusPolicy: Qt.TabFocus
        hint: qsTr("Remove from queue")
        background: Item {
            Rectangle {
                id: badge
                objectName: "removeBadge"
                anchors.centerIn: parent
                width: T.icon - T.border * 2
                height: width
                radius: width / 2
                color: remove.hovered ? "#c92d28" : "#e43f38"
                border.color: remove.visualFocus ? T.focusRing : "white"
                border.width: T.border
                Rectangle {
                    objectName: "removeGlyph"
                    anchors.centerIn: badge
                    width: Math.floor(badge.width / 4) * 2
                    height: T.border * 2
                    radius: height / 2
                    color: "white"
                }
            }
        }
        onClicked: n.removeUpcoming(row.entry)
    }
    // In the place of the time. The whole row can be dragged, and this says so.
    ActionButton {
        objectName: "queueGrip"
        property bool mediaTarget: true
        visible: row.gripped
        x: row.columns.timeX + row.columns.time - width + 5
        width: size + 10
        height: parent.height
        focusPolicy: Qt.NoFocus
        glyph: "grip-vertical"
        size: 16
        tint: T.dim
        cursor: Qt.OpenHandCursor
        hint: qsTr("Drag to reorder · Alt+↑ or Alt+↓")
        Accessible.ignored: true
        opacity: 1
        background: null
    }
}
