import QtQuick

// Which tab of the settings shows, and whether the window still waits for a first source.
QtObject {
    id: setup
    property string tab: n.online ? "look" : "source"
    // The source does not know where to connect. The welcome page stays until the first connection
    // succeeds, so that a refused token does not take the form away.
    readonly property bool unset: !n.demo && !!systemApp.loginPage.toString() && !sourceSession.configured
    property bool welcome: unset

    function show(name) {
        tab = name;
        n.visit("settings");
    }
    onUnsetChanged: if (unset)
        welcome = true
    // A lost source is fixed on its own tab. A new visit then starts with the first tab again.
    readonly property bool online: n.online
    onOnlineChanged: {
        tab = online ? "look" : "source";
        if (online)
            welcome = false;
    }
    // From here on, it no longer follows the source by itself.
    Component.onCompleted: welcome = unset
}
