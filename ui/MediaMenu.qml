import QtQuick
import QtQuick.Controls

Menu {
    id: menu
    property var item: ({})
    function showFor(entry) {
        if (!n.canPlay) return;
        item = entry;
        popup();
    }
    function enqueue(next) {
        if (n.demo)
            n.alert("Démonstration · file simulée");
        else
            player.enqueue(item.key, next);
    }
    padding: T.gap
    implicitWidth: T.railWidth + T.margin
    background: Rectangle {
        color: T.surface
        radius: T.radius
        border.color: T.line
        border.width: T.border
    }
    component Choice: MenuItem {
        implicitHeight: T.row
        leftPadding: T.pad
        contentItem: LabelText {
            text: parent.text
        }
        background: Rectangle {
            radius: T.radius
            color: parent.highlighted ? T.hover : "transparent"
        }
    }
    Choice {
        text: "Lire"
        onTriggered: n.play(menu.item)
    }
    Choice {
        text: "Lire ensuite"
        enabled: n.canQueue
        onTriggered: menu.enqueue(true)
    }
    Choice {
        text: "Ajouter à la file"
        enabled: n.canQueue
        onTriggered: menu.enqueue(false)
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
