import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Search, destinations, playlists, settings and the source. The rows touch one another, so that a
// low window keeps room for the playlists.
ColumnLayout {
    id: column
    property alias search: search
    property alias playlists: playlistList
    readonly property bool light: T.bg.hslLightness > 0.5
    readonly property int rowHeight: T.tight ? 31 : T.compact ? 34 : 37
    readonly property int playlistHeight: T.tight ? 32 : T.compact ? 36 : 39
    readonly property int textSize: T.tight ? T.body - 1 : T.body
    // From the edge of a row to its icon, and from the icon to its label.
    readonly property int inset: 11
    readonly property int iconSpacing: T.tight ? 10 : 13
    // The name of a group stands close to what follows it.
    readonly property int headingHeight: T.tight ? 34 : T.compact ? 40 : 46
    readonly property int headingFoot: T.tight ? 5 : 7
    // The cover of a fixed player stands right below. The name of the application then keeps its
    // distance from it, and joins the settings above.
    readonly property bool overPlayer: T.fixed && !T.playerTop
    spacing: 0

    // The surface of a row. The current page is lit like the glass.
    component Plate: Rectangle {
        id: plate
        required property bool lit
        required property bool hovered
        required property bool focused
        radius: T.radius
        color: Qt.alpha(T.text, hovered && !lit ? 0.05 : 0)
        Behavior on color {
            enabled: T.fast > 0
            ColorAnimation { duration: T.fast; easing.type: T.curve }
        }
        Rectangle {
            anchors.fill: parent
            radius: plate.radius
            opacity: plate.lit ? 1 : 0
            visible: opacity > 0
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Qt.alpha(T.glassAccent, column.light ? 1 : 0.21) }
                GradientStop { position: 1; color: Qt.alpha(T.glassAccent, column.light ? 1 : 0.1) }
            }
            Behavior on opacity {
                enabled: T.fast > 0
                NumberAnimation { duration: T.fast; easing.type: T.curve }
            }
        }
        Rectangle {
            anchors.fill: parent
            visible: plate.lit || plate.focused
            radius: plate.radius
            color: "transparent"
            border.width: plate.focused ? T.focusWidth : T.border
            border.color: plate.focused ? T.focusRing : Qt.alpha(T.glassAccent, 0.08)
        }
    }
    component Destination: ActionButton {
        id: destination
        required property string target
        objectName: "navigate-" + target
        Layout.fillWidth: true
        implicitHeight: column.rowHeight
        alignLeft: true
        leftPadding: column.inset
        spacing: column.iconSpacing
        text: n.labels[target]
        font.pixelSize: column.textSize
        font.weight: active ? Font.Bold : Font.Medium
        active: n.page === target
        tint: active && column.light ? T.glassInk : T.text
        icon.color: active && !column.light ? T.mark : tint
        background: Plate {
            lit: destination.active
            hovered: destination.hovered
            focused: destination.visualFocus
        }
        onClicked: n.visit(target)
    }
    component Heading: LabelText {
        Layout.fillWidth: true
        Layout.preferredHeight: column.headingHeight
        leftPadding: column.inset
        bottomPadding: column.headingFoot
        verticalAlignment: Text.AlignBottom
        font.pixelSize: T.small
        font.weight: T.semibold
        color: T.dim
    }
    // A heading that leads to the page of what it names.
    component HeadingLink: AbstractButton {
        id: link
        required property string target
        readonly property bool active: n.page === target
        readonly property color ink: active ? T.mark : hovered || visualFocus ? T.text : T.dim
        objectName: "navigate-" + target
        Layout.fillWidth: true
        implicitHeight: column.headingHeight
        text: n.labels[target]
        focusPolicy: Qt.TabFocus
        padding: 0
        leftPadding: column.inset
        bottomPadding: column.headingFoot
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        contentItem: Item {
            Row {
                anchors.bottom: parent.bottom
                spacing: 3
                LabelText {
                    id: words
                    text: link.text
                    font.pixelSize: T.small
                    font.weight: T.semibold
                    color: link.ink
                }
                Glyph {
                    anchors.verticalCenter: words.verticalCenter
                    glyph: "chevron-right"
                    size: 14
                    color: link.ink
                }
            }
        }
        background: Item {
            Rectangle {
                visible: link.visualFocus
                x: column.inset - 5
                y: parent.height - height - column.headingFoot + 4
                width: words.width + 27
                height: words.height + 8
                radius: 6
                color: "transparent"
                border.width: T.focusWidth
                border.color: T.focusRing
            }
        }
        Keys.onReturnPressed: clicked()
        Keys.onEnterPressed: clicked()
        onClicked: n.visit(target)
    }

    SearchBox {
        id: search
        objectName: "searchField"
        visible: n.canSearch
        enabled: n.canSearch && T.showSidebar
        Layout.fillWidth: true
        // Stop above a floating player. The shell already ends at a fixed one.
        selectorHeight: win.shellHeight - column.y - height - 2 * T.gap
            - (T.playerSpace ? T.playerSpace + T.pad : 0)
        onResultsRequested: content.item?.focusSearchResults?.()
        onFinished: stage.forceActiveFocus()
    }
    Destination {
        target: "home"
        glyph: "house"
        visible: n.canHome
        Layout.topMargin: T.tight ? 11 : T.compact ? 15 : 20
    }
    Heading {
        text: "Bibliothèque"
        visible: n.canBrowse
    }
    Repeater {
        model: [["albums", "disc-3"], ["artists", "users-round"], ["tracks", "music-2"]]
        Destination {
            required property var modelData
            target: modelData[0]
            glyph: modelData[1]
            visible: n.canBrowse
        }
    }
    RowLayout {
        visible: n.canBrowse
        spacing: 0
        HeadingLink { target: "playlists" }
        ActionButton {
            id: newPlaylist
            objectName: "newPlaylist"
            visible: n.playlists.canCreate
            Layout.alignment: Qt.AlignBottom
            Layout.rightMargin: 3
            implicitWidth: 31
            implicitHeight: 31
            glyph: "plus"
            size: 17
            tint: T.dim
            hint: qsTr("New playlist")
            background: Plate {
                lit: false
                hovered: newPlaylist.hovered
                focused: newPlaylist.visualFocus
            }
            onClicked: playlistDialogs.create()
        }
    }
    ListView {
        id: playlistList
        objectName: "sidebarPlaylistList"
        Layout.fillWidth: true
        Layout.fillHeight: true
        clip: true
        keyNavigationEnabled: false
        // The row before the first one that shows has to exist for the keyboard.
        displayMarginBeginning: 1
        model: sidebarPlaylists
        ThemeScrollAnchor {
            view: playlistList
            cellHeight: column.playlistHeight
        }
        FocusReveal {
            view: playlistList
            bare: true
        }
        delegate: ItemDelegate {
            id: playlist
            required property var modelData
            required property int index
            readonly property int coverSize: T.tight ? 23 : 26
            readonly property bool mediaTarget: true
            readonly property var entry: modelData
            readonly property bool selected: n.page === "detail" && n.detail.key === modelData.key
            // While songs are dragged, only the playlist that would get them is lit.
            readonly property bool lit: songDrag.dragging ? songDrag.target?.key === modelData.key : selected
            Accessible.name: modelData.title
            Accessible.onPressAction: clicked()
            ToolTip.visible: hovered && playlistTitle.truncated
            ToolTip.text: modelData.title
            ToolTip.delay: T.tooltipDelay
            // Tab stops once in the list, on the last playlist that the arrows reached.
            focusPolicy: ListView.isCurrentItem ? Qt.TabFocus : Qt.NoFocus
            onActiveFocusChanged: if (activeFocus)
                playlistList.currentIndex = index
            Keys.onReturnPressed: clicked()
            Keys.onEnterPressed: clicked()
            Keys.forwardTo: [playlistContext]
            MediaContext {
                id: playlistContext
                entry: playlist.entry
            }
            HoverHandler { cursorShape: Qt.PointingHandCursor }
            width: ListView.view.width
            height: column.playlistHeight
            // Dragged songs stop the hovering.
            opacity: hovered || visualFocus || songDrag.dragging && lit ? 1 : T.whole(playlist, playlistList)
            verticalPadding: (height - coverSize) / 2
            // The cover stands under the icons above, and the name under their labels.
            leftPadding: column.inset - Math.round((coverSize - T.icon) / 2)
            rightPadding: T.gap
            background: Plate {
                lit: playlist.lit
                hovered: playlist.hovered
                focused: playlist.visualFocus
            }
            contentItem: RowLayout {
                spacing: column.inset + T.icon + column.iconSpacing - playlist.leftPadding - playlist.coverSize
                opacity: songDrag.dragging && songDrag.refused(playlist.modelData) ? T.muted : 1
                Behavior on opacity {
                    enabled: T.fast > 0
                    NumberAnimation { duration: T.fast; easing.type: T.curve }
                }
                Cover {
                    objectName: "sidebarPlaylistCover"
                    Layout.preferredWidth: playlist.coverSize
                    Layout.preferredHeight: playlist.coverSize
                    radius: 6
                    outline: Qt.alpha(T.text, 0.1)
                    art: modelData.art
                }
                LabelText {
                    id: playlistTitle
                    objectName: "sidebarPlaylistTitle"
                    Layout.fillWidth: true
                    text: modelData.title
                    color: playlist.lit && column.light ? T.glassInk : T.text
                    textFormat: Text.PlainText
                    font.pixelSize: column.textSize
                    font.weight: playlist.lit ? Font.Bold : Font.Medium
                }
            }
            onClicked: n.open(modelData)
        }
    }
    Destination {
        target: "settings"
        glyph: "settings-2"
    }
    Rectangle {
        visible: !column.overPlayer
        Layout.fillWidth: true
        Layout.topMargin: T.tight ? 6 : 11
        implicitHeight: T.border
        color: Qt.alpha(T.text, 0.12)
    }
    RowLayout {
        Layout.topMargin: T.tight || column.overPlayer ? 8 : 13
        Layout.bottomMargin: column.overPlayer ? T.tight ? 6 : 12 : 0
        Layout.leftMargin: column.inset
        spacing: 10
        Image {
            readonly property int side: T.tight ? 27 : 32
            source: "../assets/icon.svg"
            sourceSize: Qt.size(side, side)
        }
        ColumnLayout {
            spacing: 0
            LabelText {
                text: "Sillage"
                font.pixelSize: T.tight ? T.body : T.body + 1
                font.weight: T.semibold
                font.letterSpacing: -0.3
            }
            LabelText {
                Layout.fillWidth: true
                text: n.demo ? "Démonstration" : sourceSession.status
                color: T.dim
                font.pixelSize: T.small
            }
        }
    }
}
