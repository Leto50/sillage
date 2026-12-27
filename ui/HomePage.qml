import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Renders the shelves that the home composer publishes, whatever their producer.
ListView {
    id: view
    objectName: "homePage"
    required property QtObject colors
    property var rails: ({})
    // Room for the toolbar.
    readonly property int inset: T.titleTop
    property int placed: 0
    // The header grows upwards. Follow it, so that the shelves keep their place.
    onInsetChanged: {
        if (placed && contentY !== originY)
            contentY -= inset - placed;
        placed = inset;
    }
    HeaderAnchor { target: view }
    FocusReveal { view: view }
    // The arrows of the window go from one shelf to the next.
    keyNavigationEnabled: false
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
    // The last shelf has its own space below it.
    bottomMargin: T.pageBottom + T.pad - T.shelfSpacing
    // Shelves load their items when their delegate exists: what is visible, plus one screen.
    cacheBuffer: Math.max(0, height)
    model: home
    clip: true
    ScrollBar.vertical: ThemeScrollBar {
        colors: view.colors
        topPadding: view.inset
    }
    Component.onCompleted: Qt.callLater(positionViewAtBeginning)
    Connections {
        target: n
        function onNavigated() {
            Qt.callLater(view.positionViewAtBeginning);
        }
    }
    header: PageTitle {
        width: view.width - 2 * T.margin
        height: implicitHeight + (T.tight ? 8 : 21)
        topPadding: view.inset
        colors: view.colors
        text: n.labels.home
    }
    delegate: HomeShelf {
        width: view.width - 2 * T.margin
        colors: view.colors
        rails: view.rails
    }
    footer: ColumnLayout {
        width: view.width - 2 * T.margin
        spacing: T.gap
        Item {
            visible: home.outcome !== "ready"
            Layout.preferredHeight: T.pad
        }
        LabelText {
            objectName: "homeStatus"
            Layout.fillWidth: true
            visible: !!text
            color: view.colors.dim
            wrapMode: Text.Wrap
            text: !n.online ? "Connectez une source dans les réglages."
                : home.outcome === "retrying" || home.loading && !home.count ? qsTr("Loading…")
                : home.outcome === "empty" ? qsTr("Nothing to show yet. Add music to your library and it will appear here.") : ""
        }
        Retry {
            objectName: "homeRetry"
            colors: view.colors
            readonly property bool failed: home.outcome === "failed"
            Layout.fillWidth: true
            visible: n.online && (failed || home.outcome === "ready" && home.incomplete && !home.loading)
            text: failed ? qsTr("The source did not answer.") : qsTr("Some sections could not be updated.")
            onClicked: n.refresh()
        }
    }
}
