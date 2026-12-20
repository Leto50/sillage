import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Renders the shelves that the home composer publishes, whatever their producer.
ListView {
    id: view
    objectName: "homePage"
    property var rails: ({})
    property var spotlight: null
    function shelves() {
        return Array.from(contentItem.children).filter(item => item.objectName === "homeShelf");
    }
    function capturePosition() {
        const saved = Object.assign({}, rails);
        for (const shelf of shelves())
            if (shelf.rail)
                saved[shelf.shelfId] = shelf.railOffset();
        return {offset: contentY - originY, rails: saved};
    }
    function restorePosition(position) {
        rails = position.rails || {};
        forceLayout();
        cancelFlick();
        contentY = originY + position.offset;
        returnToBounds();
        for (const shelf of shelves())
            shelf.restoreRail();
    }
    leftMargin: T.margin
    rightMargin: T.margin
    bottomMargin: T.pageBottom
    spacing: T.pad * 1.6
    // Shelves load their items when their delegate exists: what is visible, plus one screen.
    cacheBuffer: Math.max(0, height)
    model: home
    clip: true
    ScrollBar.vertical: ThemeScrollBar {}
    Component.onCompleted: Qt.callLater(positionViewAtBeginning)
    Connections {
        target: n
        function onNavigated() {
            Qt.callLater(view.positionViewAtBeginning);
        }
    }
    delegate: HomeShelf {
        id: shelf
        width: view.width - 2 * T.margin
        rails: view.rails
        Binding {
            target: view
            property: "spotlight"
            when: shelf.featured && !!shelf.rail?.currentItem
            value: shelf.rail?.currentItem?.entry ?? null
        }
    }
    footer: ColumnLayout {
        width: view.width - 2 * T.margin
        spacing: T.gap
        Item {
            Layout.preferredHeight: T.pad
        }
        LabelText {
            objectName: "homeStatus"
            Layout.fillWidth: true
            visible: !!text
            color: T.dim
            wrapMode: Text.Wrap
            text: home.loading && !home.count ? qsTr("Loading…")
                : !sourceSession.connected && !n.demo ? "Connectez une source dans les réglages."
                : home.incomplete ? qsTr("Some sections could not be updated.")
                : !home.count ? qsTr("Nothing to show yet.") : ""
        }
        ActionButton {
            objectName: "homeRetry"
            visible: home.incomplete && !home.loading
            text: qsTr("Try again")
            tint: T.accent
            onClicked: n.refresh()
        }
    }
}
