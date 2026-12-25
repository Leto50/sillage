import QtQuick

// The search in the open list: a button at the top of the page that opens into a field.
Item {
    id: finder
    property QtObject colors: T
    // The most that the open field can take.
    property real room: 240
    readonly property bool open: n.list.searching
    // The first song found, for the keys that leave the field.
    signal resultsRequested
    // The field closed while it had the keyboard.
    signal finished
    onOpenChanged: if (!open && field.focus)
        finished()
    width: open ? Math.min(240, room) : T.row
    height: T.row
    clip: true
    Behavior on width {
        enabled: T.slow > 0
        NumberAnimation {
            duration: T.slow
            easing.type: T.curve
        }
    }

    PanelButton {
        id: button
        objectName: "openListSearch"
        colors: finder.colors
        glyph: "text-search"
        hint: qsTr("Search in this list (Ctrl+F)")
        visible: !finder.open
        onClicked: n.list.search()
    }
    Glyph {
        visible: finder.open
        x: (T.row - width) / 2
        anchors.verticalCenter: parent.verticalCenter
        glyph: "text-search"
        color: finder.colors.dim
    }
    Field {
        id: field
        objectName: "listSearchField"
        visible: finder.open
        x: T.row
        width: finder.width - T.row - done.width
        height: parent.height
        leftPadding: 0
        rightPadding: 0
        topPadding: 0
        bottomPadding: 0
        verticalAlignment: TextInput.AlignVCenter
        // The glass around it is its outline.
        background: null
        color: finder.colors.text
        placeholderText: qsTr("Search in this list")
        placeholderTextColor: finder.colors.dim
        Accessible.name: placeholderText
        // The keyboard goes to the songs once they are there.
        property bool leaving: false
        onTextEdited: {
            leaving = false;
            n.list.find(text);
        }
        onAccepted: leave()
        Keys.onDownPressed: leave()
        onActiveFocusChanged: {
            leaving = false;
            // An empty field has nothing to tell once the user is somewhere else.
            if (!activeFocus && !text && Window.active)
                n.list.close();
        }
        function leave() {
            n.list.apply();
            leaving = !!n.list.query && !n.list.found;
            if (!leaving)
                finder.resultsRequested();
        }
        function arrive() {
            if (leaving)
                finder.resultsRequested();
            leaving = false;
        }
    }
    PanelButton {
        id: done
        objectName: "closeListSearch"
        colors: finder.colors
        visible: finder.open
        anchors.right: parent.right
        glyph: "x"
        // The pointer is still there when a click has opened the field, so nothing pops up.
        Accessible.name: qsTr("Close the search")
        onClicked: n.list.close()
    }
    Connections {
        target: n.list
        function onFieldWanted() {
            field.forceActiveFocus(Qt.ShortcutFocusReason);
            field.selectAll();
        }
        // The page goes back to its first song on the same signal.
        function onNarrowed() {
            Qt.callLater(field.arrive);
        }
        function onTextChanged() {
            if (field.text !== n.list.text)
                field.text = n.list.text;
        }
    }
}
