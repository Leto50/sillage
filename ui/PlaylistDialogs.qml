import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Choosing a playlist, naming one and deleting one. One of them is open at a time.
Item {
    id: dialogs
    readonly property bool active: chooser.visible || naming.visible || erasing.visible

    function choose(items) {
        chooser.items = items;
        filter.clear();
        n.playlists.list();
        chooser.open();
    }
    function create(items = []) {
        naming.target = null;
        naming.items = items;
        name.text = "";
        naming.open();
    }
    function rename(playlist) {
        naming.target = playlist;
        naming.items = [];
        name.text = playlist.title;
        naming.open();
    }
    function erase(playlist) {
        erasing.target = playlist;
        erasing.open();
    }
    function close() {
        chooser.close();
        naming.close();
        erasing.close();
    }
    Connections {
        target: n.playlists
        function onDismissed() {
            dialogs.close();
        }
        function onRemoved(key) {
            if (naming.target?.key === key || erasing.target?.key === key)
                dialogs.close();
        }
    }

    PlaylistDialog {
        id: chooser
        objectName: "playlistChooser"
        property var items: []
        readonly property string wanted: filter.text.trim().toLowerCase()
        onWantedChanged: choices.currentIndex = choices.next(-1, 1)
        function matches(title) {
            return !wanted || title.toLowerCase().includes(wanted);
        }
        title: qsTr("Add to playlist")
        subtitle: items.length === 1 ? [items[0].title, items[0].artist].filter(Boolean).join("  ·  ") : ""
        onOpened: choices.forceActiveFocus(Qt.TabFocusReason)

        Field {
            id: filter
            objectName: "playlistFilter"
            Layout.fillWidth: true
            Layout.topMargin: T.gap
            // A short list is faster to read than to filter.
            visible: choices.total > 8
            placeholderText: qsTr("Find a playlist")
            Accessible.name: placeholderText
            Keys.onDownPressed: choices.forceActiveFocus(Qt.TabFocusReason)
            onAccepted: choices.currentItem?.pick()
        }
        ActionButton {
            objectName: "chooseNewPlaylist"
            Layout.fillWidth: true
            visible: n.playlists.canCreate
            alignLeft: true
            glyph: "plus"
            text: qsTr("New playlist")
            focusPolicy: Qt.StrongFocus
            Keys.onReturnPressed: clicked()
            Keys.onEnterPressed: clicked()
            Keys.onDownPressed: choices.forceActiveFocus(Qt.TabFocusReason)
            onClicked: {
                const items = chooser.items;
                chooser.close();
                dialogs.create(items);
            }
        }
        ListView {
            id: choices
            objectName: "playlistChoices"
            readonly property int total: n.demo ? n.playlists.choices.length : n.playlists.choices.count
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(T.track, Math.min(contentHeight, 6.5 * T.track, dialogs.height * 0.5))
            clip: true
            activeFocusOnTab: true
            keyNavigationEnabled: true
            model: n.playlists.choices
            currentIndex: 0
            ScrollBar.vertical: ThemeScrollBar {}
            Keys.onReturnPressed: currentItem?.pick()
            Keys.onEnterPressed: currentItem?.pick()
            Keys.onSpacePressed: currentItem?.pick()
            Keys.onDownPressed: step(1)
            Keys.onUpPressed: step(-1)
            // The next row that the filter keeps, or -1.
            function next(from, by) {
                for (let at = from + by; at >= 0 && at < total; at += by) {
                    if (chooser.matches((n.demo ? model[at] : model.at(at)).title))
                        return at;
                }
                return -1;
            }
            function step(by) {
                const at = next(currentIndex, by);
                if (at >= 0)
                    currentIndex = at;
            }
            delegate: ItemDelegate {
                id: choice
                required property var modelData
                required property int index
                readonly property bool shown: chooser.matches(modelData.title)
                function pick() {
                    if (!shown)
                        return;
                    const items = chooser.items;
                    chooser.close();
                    n.playlists.add(modelData, items);
                }
                objectName: "playlistChoice"
                width: ListView.view.width
                height: shown ? T.track : 0
                visible: shown
                focusPolicy: Qt.NoFocus
                Accessible.name: modelData.title
                verticalPadding: 0
                horizontalPadding: T.gap
                HoverHandler {
                    cursorShape: Qt.PointingHandCursor
                }
                background: Rectangle {
                    radius: T.radius
                    color: choice.hovered ? T.hover : "transparent"
                    border.width: choice.ListView.isCurrentItem && choices.activeFocus ? (T.immersive ? T.border : T.focusWidth) : 0
                    border.color: T.focusRing
                }
                contentItem: RowLayout {
                    spacing: T.pad
                    Cover {
                        Layout.preferredWidth: T.row
                        Layout.preferredHeight: T.row
                        art: choice.modelData.art
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        LabelText {
                            Layout.fillWidth: true
                            text: choice.modelData.title
                            textFormat: Text.PlainText
                            font.weight: Font.DemiBold
                        }
                        LabelText {
                            Layout.fillWidth: true
                            visible: !!text
                            text: choice.modelData.artist || ""
                            textFormat: Text.PlainText
                            color: T.dim
                            font.pixelSize: T.small
                        }
                    }
                }
                onClicked: pick()
            }
            LabelText {
                objectName: "playlistChoicesState"
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                visible: !!text
                color: T.dim
                text: choices.total ? (choices.currentIndex < 0 ? qsTr("No playlist has this name.") : "") : n.playlists.listing ? qsTr("Loading playlists…")
                    : n.playlists.listingFailed ? qsTr("Your playlists could not be loaded.")
                    : qsTr("No playlist accepts tracks yet.")
            }
        }
        ActionButton {
            Layout.alignment: Qt.AlignRight
            pill: true
            text: qsTr("Cancel")
            onClicked: chooser.close()
        }
    }

    PlaylistDialog {
        id: naming
        objectName: "playlistNaming"
        property var target: null
        property var items: []
        readonly property string entered: name.text.trim()
        readonly property bool valid: !!entered && entered !== target?.title
        title: target ? qsTr("Rename playlist") : qsTr("New playlist")
        subtitle: !target && items.length === 1 ? qsTr("With %1").arg(items[0].title) : ""
        onOpened: {
            name.forceActiveFocus(Qt.TabFocusReason);
            name.selectAll();
        }
        function accept() {
            if (!valid)
                return;
            const playlist = target, media = items, text = entered;
            close();
            if (playlist)
                n.playlists.rename(playlist, text);
            else
                n.playlists.create(text, media);
        }
        Field {
            id: name
            objectName: "playlistName"
            Layout.fillWidth: true
            Layout.topMargin: T.gap
            maximumLength: 200
            placeholderText: qsTr("Name")
            Accessible.name: placeholderText
            onAccepted: naming.accept()
        }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            Layout.topMargin: T.gap
            spacing: T.gap
            ActionButton {
                pill: true
                text: qsTr("Cancel")
                onClicked: naming.close()
            }
            ActionButton {
                objectName: "acceptPlaylistName"
                pill: true
                primary: true
                enabled: naming.valid
                text: naming.target ? qsTr("Rename") : qsTr("Create")
                onClicked: naming.accept()
            }
        }
    }

    PlaylistDialog {
        id: erasing
        objectName: "playlistErasing"
        property var target: null
        title: qsTr("Delete “%1”?").arg(target?.title ?? "")
        subtitle: qsTr("The playlist is deleted for good. Its tracks stay in your library.")
        // Enter must not delete by surprise.
        onOpened: keepPlaylist.forceActiveFocus(Qt.TabFocusReason)
        RowLayout {
            Layout.alignment: Qt.AlignRight
            Layout.topMargin: T.gap
            spacing: T.gap
            ActionButton {
                id: keepPlaylist
                objectName: "keepPlaylist"
                pill: true
                text: qsTr("Cancel")
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
                onClicked: erasing.close()
            }
            ActionButton {
                objectName: "erasePlaylist"
                pill: true
                text: qsTr("Delete playlist")
                tint: T.danger
                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
                onClicked: {
                    const playlist = erasing.target;
                    erasing.close();
                    n.playlists.erase(playlist);
                }
            }
        }
    }
}
