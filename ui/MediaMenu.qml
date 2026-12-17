import QtQuick
import QtQuick.Controls

Menu {
    id: menu
    objectName: "mediaMenu"
    required property Item windowContent
    property Item opener
    parent: opener || windowContent
    focus: true
    closePolicy: Popup.CloseOnEscape | (opener ? Popup.CloseOnPressOutsideParent : Popup.CloseOnPressOutside)
    property var item: ({})
    readonly property var details: n.withMediaDetails(item)
    readonly property var favorite: n.preference(item, false)
    readonly property var dislike: n.preference(item, true)
    function available(entry) {
        return !!entry.key && (n.canPlay || n.canBrowse || n.canRemove(entry));
    }
    function toggleFor(entry, button) {
        if (visible && opener === button)
            close();
        else
            showFor(entry, button, null, button);
    }
    function showFor(entry, anchor, position, button = null) {
        if (!available(entry))
            return;
        opener = button;
        item = entry;
        if (!n.demo && ((details.kind === "track" && (!details.album?.key || !details.artists?.length
                          || details.artists.some(artist => !artist.key)))
                        || n.preference(entry, false) === undefined && n.canSetPreference(entry, false)))
            player.resolveMedia(entry.key);
        if (anchor) {
            const point = anchor.mapToItem(menu.parent, position ?? Qt.point(0, anchor.height));
            popup(point.x, point.y);
        } else {
            popup();
        }
    }
    onOpened: {
        if (currentIndex >= 0)
            return;
        for (let index = 0; index < count; ++index) {
            const choice = itemAt(index);
            if (choice?.enabled && choice.visible) {
                currentIndex = index;
                return;
            }
        }
    }
    padding: T.gap
    implicitWidth: Math.max(T.railWidth + T.margin, implicitContentWidth + 2 * padding)
    background: Rectangle {
        color: T.surface
        radius: T.radius
        border.color: T.line
        border.width: T.border
    }
    component Choice: MenuItem {
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        Keys.onReturnPressed: if (enabled) triggered()
        Keys.onEnterPressed: if (enabled) triggered()
        implicitHeight: T.row
        leftPadding: T.pad
        contentItem: LabelText {
            text: parent.text
            textFormat: Text.PlainText
        }
        background: Rectangle {
            radius: T.radius
            color: parent.highlighted ? T.hover : "transparent"
        }
    }
    Choice {
        text: qsTr("Play now")
        enabled: n.canPlay
        onTriggered: menu.item.id ? n.playUpcoming(menu.item) : n.play(menu.item, false, false)
    }
    Choice {
        text: qsTr("Play next")
        enabled: n.canQueue
        onTriggered: n.enqueue(menu.item, true)
    }
    Choice {
        text: qsTr("Add to queue")
        enabled: n.canQueue
        onTriggered: n.enqueue(menu.item)
    }
    Choice {
        objectName: "favoriteChoice"
        text: menu.favorite === true ? qsTr("Remove from favorites") : qsTr("Add to favorites")
        enabled: menu.favorite !== undefined && n.canSetPreference(menu.item, false)
        onTriggered: n.setPreference(menu.item, false, !menu.favorite)
    }
    Choice {
        text: menu.dislike === true ? qsTr("Undo dislike") : qsTr("Dislike")
        enabled: menu.dislike !== undefined && n.canSetPreference(menu.item, true)
        onTriggered: n.setPreference(menu.item, true, !menu.dislike)
    }
    Choice {
        objectName: "removeChoice"
        text: qsTr("Remove from queue")
        visible: !!menu.item.id
        height: visible ? implicitHeight : 0
        enabled: n.canRemove(menu.item)
        onTriggered: n.removeUpcoming(menu.item)
    }
    Choice {
        text: qsTr("Go to album")
        visible: n.canBrowse && !!menu.details.album?.key
        height: visible ? implicitHeight : 0
        onTriggered: n.open(menu.details.album)
    }
    Instantiator {
        model: (menu.details.artists || []).filter(artist => artist.key)
        delegate: Choice {
            required property var modelData
            text: qsTr("Go to %1").arg(modelData.title)
            enabled: n.canBrowse
            onTriggered: n.open(modelData)
        }
        onObjectAdded: (index, object) => menu.addItem(object)
        onObjectRemoved: (index, object) => menu.removeItem(object)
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
