import QtQuick
import QtQuick.Controls

// Between two groups of choices.
MenuSeparator {
    property bool offered: true
    visible: offered
    height: offered ? implicitHeight : 0
    padding: 0
    topPadding: 6
    bottomPadding: 6
    leftPadding: 11
    rightPadding: 11
    contentItem: Rectangle {
        implicitHeight: T.border
        color: T.hair
    }
}
