import QtQuick
import QtQuick.Controls

// The settings, one tab at a time. The source brings the rows of its own tab.
Flickable {
    id: preferences
    objectName: "preferencesPage"
    required property PageGlass glass
    readonly property QtObject colors: glass.colors
    readonly property var tabs: [
        {value: "look", text: qsTr("Appearance")},
        {value: "layout", text: qsTr("Layout")},
        {value: "source", text: qsTr("Source")},
        {value: "services", text: qsTr("Services")}
    ]
    function capturePosition() {
        return {tab: setup.tab, offset: contentY};
    }
    function restorePosition(position) {
        setup.tab = position.tab;
        body.forceLayout();
        cancelFlick();
        contentY = position.offset;
        returnToBounds();
    }
    FocusReveal {
        view: preferences
    }
    Connections {
        target: setup
        function onTabChanged() {
            preferences.cancelFlick();
            preferences.contentY = 0;
        }
    }
    clip: true
    contentWidth: width
    contentHeight: body.y + body.height + T.pageBottom
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ThemeScrollBar {
        colors: preferences.colors
        topPadding: T.pageTop
    }

    Column {
        id: body
        x: T.margin
        y: T.titleTop
        width: preferences.width - 2 * T.margin
        PageHead {
            width: parent.width
            colors: preferences.colors
            text: n.labels.settings
        }
        Segments {
            objectName: "settingsTabs"
            colors: preferences.colors
            room: body.width
            prefix: "settings-"
            choices: preferences.tabs
            current: setup.tab
            onChosen: value => setup.tab = value
        }
        Item {
            width: 1
            height: body.width < 760 ? 20 : 30
        }
        Loader {
            objectName: "settingsTab"
            readonly property QtObject colors: preferences.colors
            width: parent.width
            sourceComponent: ({look, layout, source, services})[setup.tab]
        }
    }
    Component {
        id: look
        LookSettings {
            glass: preferences.glass
        }
    }
    Component {
        id: layout
        LayoutSettings {}
    }
    Component {
        id: services
        ServiceSettings {}
    }
    Component {
        id: source
        SourceSettings {}
    }
}
