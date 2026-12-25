import Sillage 1.0
import QtQuick
import QtQuick.Controls

// The global search field and its suggestions. Typing never navigates.
Field {
    id: box
    // Height left for the selector between the field and the player or window edge.
    property real selectorHeight: 0
    // True while the selector accepts keyboard input, excluding its closing animation.
    property bool suggesting: false
    signal resultsRequested
    // A suggestion was chosen, so the field needs the focus no more.
    signal finished

    readonly property bool light: T.bg.hslLightness > 0.5
    implicitHeight: T.tight ? 31 : 36
    placeholderText: "Rechercher"
    placeholderTextColor: Qt.alpha(T.text, 0.8)
    font.pixelSize: T.body - 1
    leftPadding: 35
    rightPadding: shortcut.visible ? shortcut.width + 2 * T.gap : T.gap
    background: Rectangle {
        radius: T.radius
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0; color: box.light ? Qt.rgba(1, 1, 1, 0.6) : Qt.alpha(T.text, 0.09) }
            GradientStop { position: 0.6; color: box.light ? Qt.rgba(1, 1, 1, 0.5) : Qt.alpha(T.text, 0.06) }
            GradientStop { position: 1; color: box.light ? Qt.rgba(1, 1, 1, 0.4) : Qt.alpha(T.text, 0.075) }
        }
        border.color: box.activeFocus ? T.focusRing : Qt.alpha(T.text, box.light ? 0.05 : 0.19)
        border.width: box.activeFocus ? T.focusWidth : T.border
    }

    function suggest() {
        const query = text.trim();
        if (!query || !n.canSearch || !enabled) {
            dismiss();
            return;
        }
        suggestions.query = query;
        n.searches.draft(query);
        suggesting = true;
        suggestions.open();
    }
    function dismiss() {
        suggestions.close();
    }
    function choose(item) {
        dismiss();
        // The list of outputs can open next, and takes the focus then.
        finished();
        // A suggested track starts on its own, whatever page is open behind the selector.
        if (item.kind === "track")
            n.play(item);
        else
            n.open(item);
    }
    function submit() {
        const query = text.trim();
        if (!query)
            return;
        n.submitSearch(query);
        dismiss();
    }

    onTextEdited: suggest()
    onPressed: if (!suggesting)
        suggest()
    onAccepted: {
        if (suggesting && suggestions.highlightedItem)
            choose(suggestions.highlightedItem);
        else
            submit();
    }
    onActiveFocusChanged: if (!activeFocus && !mediaMenu.visible)
        dismiss()
    onEnabledChanged: if (!enabled)
        dismiss()
    Keys.onDownPressed: {
        if (suggesting)
            suggestions.move(1);
        else if (n.page === "search" && text.trim() === n.query)
            resultsRequested();
        else
            suggest();
    }
    Keys.onUpPressed: if (suggesting)
        suggestions.move(-1)
    Keys.onPressed: event => {
        const menuKey = event.key === Qt.Key_Menu
            || event.key === Qt.Key_F10 && event.modifiers === Qt.ShiftModifier;
        if (menuKey && suggesting && suggestions.highlightedItem) {
            event.accepted = true;
            suggestions.showMenu();
        }
    }

    ActionButton {
        id: button
        width: 36
        height: box.height
        glyph: "search"
        size: 16
        hint: qsTr("Search")
        background: Rectangle {
            radius: T.radius
            color: "transparent"
            border.width: button.visualFocus ? T.focusWidth : 0
            border.color: T.focusRing
        }
        onClicked: {
            box.forceActiveFocus();
            box.suggest();
        }
    }
    // The shortcut that Main.qml binds to this field.
    Rectangle {
        id: shortcut
        objectName: "searchShortcut"
        anchors.right: parent.right
        anchors.rightMargin: T.gap
        anchors.verticalCenter: parent.verticalCenter
        visible: !box.activeFocus && !box.text
        width: keys.implicitWidth + T.gap
        height: 19
        radius: 5
        color: "transparent"
        border.width: T.border
        border.color: Qt.alpha(T.text, 0.12)
        LabelText {
            id: keys
            anchors.centerIn: parent
            text: qsTr("Ctrl K")
            color: box.placeholderTextColor
            font.pixelSize: 11
            font.weight: Font.Medium
        }
    }
    Connections {
        target: n
        function onNavigated() {
            box.dismiss();
            if (n.page !== "search" || box.text.trim() !== n.query)
                box.text = n.page === "search" ? n.query : "";
        }
        function onCanSearchChanged() {
            if (!n.canSearch)
                box.dismiss();
        }
    }
    Connections {
        target: n.searches
        // A library change dropped the cached reply behind the open selector.
        function onInvalidated() {
            if (box.suggesting && n.canSearch)
                n.searches.draft(suggestions.query);
        }
    }
    SearchSuggestions {
        id: suggestions
        x: T.sidebarRight ? box.width - width : 0
        y: box.height + T.gap
        selectorHeight: box.selectorHeight
        onChosen: item => box.choose(item)
        onSubmitted: {
            box.submit();
            box.finished();
        }
        onAboutToHide: {
            box.suggesting = false;
            n.searches.cancelDraft();
        }
    }
}
