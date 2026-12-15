import QtQuick
import QtQuick.Controls

Menu {
    id: menu
    property var item: ({})
    function showFor(entry) {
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
        onTriggered: menu.enqueue(true)
    }
    Choice {
        text: "Ajouter à la file"
        onTriggered: menu.enqueue(false)
    }
    enter: Transition {
        NumberAnimation {
            property: "opacity"
            from: 0
            to: 1
            duration: T.fast
        }
    }
    exit: Transition {
        NumberAnimation {
            property: "opacity"
            from: 1
            to: 0
            duration: T.fast
        }
    }
}
