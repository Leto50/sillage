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
    signal entityOpened

    placeholderText: "Rechercher"
    leftPadding: T.row + T.gap / 2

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
        // A suggested track starts on its own, whatever page is open behind the selector.
        if (item.kind === "track") {
            n.play(item, false, false);
            return;
        }
        n.open(item);
        entityOpened();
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
        glyph: "search"
        size: T.icon - 2
        tint: T.dim
        hint: qsTr("Search")
        onClicked: {
            box.forceActiveFocus();
            box.suggest();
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
        onSubmitted: box.submit()
        onAboutToHide: {
            box.suggesting = false;
            n.searches.cancelDraft();
        }
    }
}
