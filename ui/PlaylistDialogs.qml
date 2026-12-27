import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Choosing a playlist, naming one, deleting one and taking songs out of one. One of them is open at a
// time.
Item {
    id: dialogs
    objectName: "playlistDialogs"
    readonly property bool active: chooser.visible || naming.visible || erasing.visible || removing.visible

    // Without `items`, the songs that are picked in the list.
    function choose(items = null) {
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
        // The keyboard also had the list of playlists, which may still fade out.
        naming.keyed = naming.keyed || chooser.visible && chooser.keyed;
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
    function askRemoval() {
        removing.label = n.picks.label;
        removing.open();
    }
    function close() {
        chooser.close();
        naming.close();
        erasing.close();
        removing.close();
    }
    // The playlist may change behind the question. It closes with the same words.
    Connections {
        target: n.picks
        function onLabelChanged() {
            if (selection.marked)
                removing.label = n.picks.label;
        }
    }
    // The songs of the question are not picked any more.
    Connections {
        target: selection
        function onChanged() {
            if (n.picks.any)
                return;
            removing.close();
            for (const dialog of [chooser, naming])
                if (!dialog.items)
                    dialog.close();
        }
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

    // One line of the chooser: a picture and a name, then the sign that a click adds.
    component Pick: ItemDelegate {
        id: line
        property string art: ""
        property string glyph: ""
        property bool lit: hovered
        property bool ringed: visualFocus
        implicitHeight: 54
        padding: 0
        Accessible.name: text
        HoverHandler {
            cursorShape: Qt.PointingHandCursor
        }
        background: Rectangle {
            radius: T.radius
            color: line.lit || line.ringed ? T.lit : "transparent"
            border.width: line.ringed ? (T.immersive ? T.border : T.focusWidth) : 0
            border.color: T.focusRing
        }
        contentItem: Item {
            Rectangle {
                id: tile
                x: 11
                anchors.verticalCenter: parent.verticalCenter
                width: 36
                height: width
                radius: 7
                color: line.glyph ? T.lit : "transparent"
                border.width: line.glyph ? T.border : 0
                border.color: T.hair
                Glyph {
                    anchors.centerIn: parent
                    visible: !!line.glyph
                    glyph: line.glyph
                    size: 17
                }
                Portrait {
                    anchors.fill: parent
                    visible: !line.glyph
                    corner: tile.radius
                    art: line.art
                    name: line.text
                }
            }
            LabelText {
                anchors.left: tile.right
                anchors.leftMargin: 12
                anchors.right: sign.left
                anchors.rightMargin: 12
                anchors.verticalCenter: parent.verticalCenter
                text: line.text
                textFormat: Text.PlainText
                font.weight: T.semibold
            }
            Glyph {
                id: sign
                anchors.right: parent.right
                anchors.rightMargin: 11
                anchors.verticalCenter: parent.verticalCenter
                visible: !line.glyph && (line.lit || line.ringed)
                glyph: "plus"
                size: 17
                color: T.mark
            }
        }
    }

    GlassDialog {
        id: chooser
        objectName: "playlistChooser"
        property var items: []
        readonly property string wanted: filter.text.trim().toLowerCase()
        onWantedChanged: choices.currentIndex = choices.next(-1, 1)
        function matches(title) {
            return !wanted || title.toLowerCase().includes(wanted);
        }
        title: qsTr("Add to playlist")
        lead: !items ? n.picks.label
            : items.length === 1 ? [T.named(items[0]), items[0].artist].filter(Boolean).join("  ·  ") : ""
        breadth: 440
        // The rows reach a little into the margin, so that their pictures line up with the title.
        readonly property int bleed: 11
        onOpened: {
            choices.steered = false;
            choices.forceActiveFocus(Qt.TabFocusReason);
        }

        Field {
            id: filter
            objectName: "playlistFilter"
            Layout.fillWidth: true
            Layout.topMargin: 18
            // A short list is faster to read than to filter.
            visible: choices.total > 8
            placeholderText: qsTr("Find a playlist")
            Accessible.name: placeholderText
            Keys.onDownPressed: choices.forceActiveFocus(Qt.TabFocusReason)
            onAccepted: choices.currentItem?.pick()
        }
        Pick {
            objectName: "chooseNewPlaylist"
            Layout.fillWidth: true
            Layout.topMargin: 16
            Layout.leftMargin: -chooser.bleed
            Layout.rightMargin: -chooser.bleed
            visible: n.playlists.canCreate
            glyph: "plus"
            text: qsTr("New playlist")
            focusPolicy: Qt.TabFocus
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
            // The row that the arrow keys reached has a ring. Until they are used, it is only lit.
            property bool steered: false
            Layout.fillWidth: true
            Layout.topMargin: n.playlists.canCreate ? 0 : 16
            Layout.leftMargin: -chooser.bleed
            Layout.rightMargin: -chooser.bleed
            Layout.preferredHeight: Math.max(54, Math.min(contentHeight, 6.5 * 54, dialogs.height * 0.5))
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
                steered = true;
                const at = next(currentIndex, by);
                if (at >= 0)
                    currentIndex = at;
            }
            delegate: Pick {
                id: choice
                required property var modelData
                required property int index
                readonly property bool shown: chooser.matches(modelData.title)
                readonly property bool aimed: ListView.isCurrentItem && choices.activeFocus
                function pick() {
                    if (!shown)
                        return;
                    const items = chooser.items;
                    chooser.close();
                    if (items)
                        n.playlists.add(modelData, items);
                    else
                        n.picks.addTo(modelData);
                }
                objectName: "playlistChoice"
                width: ListView.view.width
                height: shown ? implicitHeight : 0
                visible: shown
                focusPolicy: Qt.NoFocus
                art: modelData.art || ""
                text: modelData.title
                Accessible.description: modelData.artist || ""
                lit: hovered || aimed
                ringed: aimed && choices.steered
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
        answers: PaneButton {
            objectName: "cancelPlaylistChoice"
            text: qsTr("Cancel")
            onClicked: chooser.close()
        }
    }

    GlassDialog {
        id: naming
        objectName: "playlistNaming"
        property var target: null
        property var items: []
        readonly property string entered: name.text.trim()
        readonly property bool valid: !!entered && entered !== target?.title
        title: target ? qsTr("Rename playlist") : qsTr("New playlist")
        lead: target ? "" : !items ? n.picks.label : items.length === 1 ? qsTr("With “%1”").arg(T.named(items[0])) : ""
        breadth: 400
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
            else if (media)
                n.playlists.create(text, media);
            else
                n.picks.create(text);
        }
        Field {
            id: name
            objectName: "playlistName"
            Layout.fillWidth: true
            Layout.topMargin: 18
            maximumLength: 200
            placeholderText: qsTr("Name")
            Accessible.name: placeholderText
            onAccepted: naming.accept()
        }
        answers: [
            PaneButton {
                objectName: "cancelPlaylistName"
                text: qsTr("Cancel")
                onClicked: naming.close()
            },
            ActionButton {
                objectName: "acceptPlaylistName"
                pill: true
                primary: true
                enabled: naming.valid
                text: naming.target ? qsTr("Rename") : qsTr("Create")
                onClicked: naming.accept()
            }
        ]
    }

    GlassDialog {
        id: erasing
        objectName: "playlistErasing"
        property var target: null
        title: qsTr("Delete “%1”?").arg(target?.title ?? "")
        lead: qsTr("The playlist is deleted for good. Its tracks stay in your library.")
        // Enter must not delete by surprise.
        onOpened: keepPlaylist.forceActiveFocus(Qt.TabFocusReason)
        answers: [
            PaneButton {
                id: keepPlaylist
                objectName: "keepPlaylist"
                text: qsTr("Cancel")
                onClicked: erasing.close()
            },
            ActionButton {
                objectName: "erasePlaylist"
                pill: true
                primary: true
                danger: true
                text: qsTr("Delete")
                onClicked: {
                    const playlist = erasing.target;
                    erasing.close();
                    n.playlists.erase(playlist);
                }
            }
        ]
    }

    GlassDialog {
        id: removing
        objectName: "trackRemoval"
        property string label: ""
        title: qsTr("Remove %1?").arg(label)
        lead: qsTr("They leave “%1”. Nothing else changes.").arg(n.detail.title ?? "")
        // The same here.
        onOpened: keepTracks.forceActiveFocus(Qt.TabFocusReason)
        answers: [
            PaneButton {
                id: keepTracks
                objectName: "keepTracks"
                text: qsTr("Cancel")
                onClicked: removing.close()
            },
            ActionButton {
                objectName: "removeTracks"
                pill: true
                primary: true
                danger: true
                text: qsTr("Remove")
                onClicked: {
                    removing.close();
                    n.picks.remove();
                }
            }
        ]
    }
}
