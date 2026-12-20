import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Control {
    id: r
    objectName: "mediaRow"
    required property var entry
    property int number: 0
    // The album header already supplies its artwork and link.
    property bool albumRow: false
    property bool alternate: false
    property bool current: false
    property bool compact: false
    property bool upcoming: false
    // An upcoming entry that can change places, and the copy of it under the pointer.
    readonly property bool movable: upcoming && entry.movable === true
    property bool lifted: false
    readonly property bool gripped: lifted || movable && revealActions
    // Fullscreen rows are larger and sit on the scene. They answer the pointer without a fill.
    property bool immersive: false
    property bool pointing: true
    readonly property int coverSize: immersive || compact && current ? T.track - T.gap : T.row
    readonly property bool mediaTarget: true
    readonly property bool isTrack: entry.kind === "track"
    readonly property bool actionable: n.canOpen(entry)
    readonly property bool wide: !compact && isTrack && width >= 700
    readonly property bool revealActions: !lifted && (hover.hovered && pointing || context.focusWithin)
    readonly property var details: n.withMediaDetails(entry)
    readonly property var favorite: compact ? undefined : n.preference(entry, false)
    readonly property bool favoriteAvailable: !compact && isTrack && n.hasFavorites && favorite !== undefined
    readonly property real textWidth: Math.max(0, width - T.gap * 7 - T.row
        - trailing.implicitWidth - (gutter.visible ? gutter.implicitWidth : 0))
    // From 0 to 1 as a fullscreen row becomes the current one. Its cover, its title and the room
    // around them grow together.
    property real growth: immersive && current ? 1 : 0
    Behavior on growth {
        enabled: T.slow > 0
        NumberAnimation {
            duration: T.slow * 2
            easing.type: T.curve
        }
    }
    signal clicked

    height: !immersive ? T.track : T.track + T.pad + (T.margin - T.pad) * growth
    padding: 0
    focusPolicy: actionable || context.enabled ? Qt.TabFocus : Qt.NoFocus
    background: Rectangle {
        radius: T.radius
        color: r.immersive ? "transparent"
            : r.lifted ? T.surface
            : r.revealActions ? Qt.alpha(T.text, 0.10)
            : r.current && !r.compact && !r.albumRow ? Qt.alpha(T.accent, 0.12)
            : r.alternate && !r.compact ? Qt.alpha(T.text, 0.035) : "transparent"
        border.width: r.visualFocus ? T.border : 0
        border.color: T.focusRing
        Behavior on color {
            enabled: T.fast > 0
            ColorAnimation {
                duration: T.fast
                easing.type: T.curve
            }
        }
    }
    Accessible.role: isTrack ? Accessible.Button : Accessible.Link
    Accessible.name: entry.title || ""
    Accessible.description: movable ? qsTr("Alt+Up and Alt+Down move this track in the queue") : ""
    Accessible.onPressAction: if (actionable) r.clicked()
    Keys.onReturnPressed: if (actionable) r.clicked()
    Keys.onEnterPressed: if (actionable) r.clicked()
    Keys.onSpacePressed: if (actionable) r.clicked()
    Keys.forwardTo: [context]
    Keys.onPressed: event => {
        const steps = event.key === Qt.Key_Up ? -1 : event.key === Qt.Key_Down ? 1 : 0;
        if (!steps || !movable || event.modifiers !== Qt.AltModifier)
            return;
        event.accepted = true;
        n.stepUpcoming(entry, steps);
    }
    HoverHandler {
        id: hover
        cursorShape: !r.pointing ? Qt.BlankCursor : r.actionable ? Qt.PointingHandCursor : undefined
    }
    MouseArea {
        anchors.fill: parent
        enabled: r.actionable
        cursorShape: r.pointing ? Qt.PointingHandCursor : Qt.BlankCursor
        onClicked: r.clicked()
    }
    MediaContext {
        id: context
        entry: r.entry
        playInDetail: !r.compact
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: r.immersive ? T.margin * 0.75 : T.gap
        anchors.rightMargin: T.gap
        spacing: r.immersive ? T.pad : r.compact ? T.gap / 2 : T.gap

        Item {
            id: gutter
            visible: !r.albumRow && r.number > 0 || !r.compact && r.isTrack && n.hasFavorites
            implicitWidth: r.compact ? T.row / 2 : T.row - T.gap
            implicitHeight: T.row
            LabelText {
                anchors.fill: parent
                visible: !r.albumRow && !favoriteButton.visible && !r.gripped
                text: r.number > 0 ? r.number : ""
                color: T.dim
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: T.small
            }
            ActionButton {
                id: favoriteButton
                objectName: "favoriteShortcut"
                property bool mediaTarget: true
                anchors.fill: parent
                visible: r.favoriteAvailable && (r.revealActions || activeFocus)
                enabled: n.canSetPreference(r.entry, false)
                focusPolicy: Qt.TabFocus
                text: r.favorite === true ? "♥" : "♡"
                tint: r.favorite === true ? T.accent : T.dim
                hint: r.favorite === true ? qsTr("Remove from favorites") : qsTr("Add to favorites")
                onClicked: n.setPreference(r.entry, false, r.favorite !== true)
            }
        }
        Item {
            Layout.preferredWidth: r.coverSize
            Layout.preferredHeight: r.coverSize
            Cover {
                id: cover
                visible: !r.albumRow
                anchors.centerIn: parent
                // The current cover grows in place on the scene, so the titles stay aligned.
                width: r.coverSize + T.gap * 1.5 * r.growth
                art: r.albumRow ? "" : r.entry.art || ""
            }
            LabelText {
                anchors.fill: parent
                visible: r.albumRow && !playShortcut.visible
                text: r.number
                color: r.current ? T.accent : T.dim
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: T.body
            }
            ActionButton {
                id: playShortcut
                objectName: "trackPlayShortcut"
                property bool mediaTarget: true
                anchors.fill: cover
                size: T.icon
                visible: r.actionable && r.isTrack && (r.revealActions || activeFocus)
                focusPolicy: Qt.TabFocus
                glyph: r.compact && r.current && n.playing ? "pause" : "play"
                hint: glyph === "pause" ? qsTr("Pause") : qsTr("Play track")
                tint: r.albumRow ? T.text : "white"
                background: Rectangle {
                    radius: Math.min(T.radius, width / 6)
                    color: r.albumRow ? "transparent" : Qt.rgba(0, 0, 0, 0.52)
                    border.width: parent.visualFocus ? T.border : 0
                    border.color: T.focusRing
                }
                onClicked: r.clicked()
            }
            ActionButton {
                id: remove
                objectName: "removeUpcoming"
                property bool mediaTarget: true
                width: T.icon + T.border * 6
                height: width
                x: T.border * 2 - width / 2
                y: (parent.height - r.height) / 2
                visible: r.upcoming && n.canRemove(r.entry) && (r.revealActions || activeFocus)
                focusPolicy: Qt.TabFocus
                hint: qsTr("Remove from queue")
                background: Item {
                    Rectangle {
                        id: badge
                        objectName: "removeBadge"
                        anchors.centerIn: parent
                        width: T.icon - T.border * 2
                        height: width
                        radius: width / 2
                        color: remove.hovered ? "#c92d28" : "#e43f38"
                        border.color: remove.visualFocus ? T.focusRing : "white"
                        border.width: T.border
                        Rectangle {
                            objectName: "removeGlyph"
                            anchors.centerIn: badge
                            width: Math.floor(badge.width / 4) * 2
                            height: T.border * 2
                            radius: height / 2
                            color: "white"
                        }
                    }
                }
                onClicked: n.removeUpcoming(r.entry)
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            spacing: 0
            RowLayout {
                Layout.fillWidth: true
                spacing: T.gap / 2
                LabelText {
                    id: trackTitle
                    objectName: "trackTitle"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    Layout.maximumWidth: Math.ceil(implicitWidth)
                    text: r.entry.title || qsTr("Untitled")
                    textFormat: Text.PlainText
                    color: r.current && (r.immersive || !r.compact) ? T.accent : T.text
                    font.weight: Font.DemiBold
                    font.pixelSize: r.immersive ? T.body + (r.current ? 8 : 3) : r.compact && r.current ? T.body + 2 : r.compact ? T.small + 1 : T.body
                    // The text has its final size at once and only looks like it grows.
                    transformOrigin: Item.Left
                    scale: r.immersive ? (T.body + 3 + 5 * r.growth) / font.pixelSize : 1
                    wrapMode: r.wide ? Text.Wrap : Text.NoWrap
                    maximumLineCount: r.wide ? 2 : 1
                    HoverHandler { id: titleHover }
                    ToolTip.visible: truncated && (titleHover.hovered || r.activeFocus)
                    ToolTip.text: text
                    ToolTip.delay: T.tooltipDelay
                }
                LabelText {
                    visible: !r.compact && r.favorite === true
                    opacity: favoriteButton.visible ? 0 : 1
                    text: "♥"
                    color: T.accent
                    font.pixelSize: T.small
                }
                Item { Layout.fillWidth: true }
            }
            Loader {
                Layout.fillWidth: true
                visible: !r.wide
                active: visible
                sourceComponent: MediaCredits {
                    entry: r.details
                    fallback: T.kind(r.entry.kind)
                    showAlbum: r.immersive
                    fontSize: r.immersive ? T.body : T.small
                }
            }
            Loader {
                Layout.fillWidth: true
                visible: !r.wide && !r.immersive && !r.albumRow && !!r.details.album?.title
                active: visible
                sourceComponent: MediaCredits {
                    entry: r.details
                    showArtists: false
                    showAlbum: true
                }
            }
        }
        Loader {
            Layout.preferredWidth: Math.round(r.textWidth * 0.26)
            Layout.minimumWidth: 0
            visible: r.wide
            active: visible
            sourceComponent: ColumnLayout {
                readonly property var artistLinks: r.details.artists || []
                spacing: 0
                MediaCredits {
                    Layout.fillWidth: true
                    entry: r.details
                    artistCredits: parent.artistLinks.slice(0, 1)
                    lines: parent.artistLinks.length > 1 ? 1 : 2
                    fontSize: T.body - 1
                }
                MediaCredits {
                    Layout.fillWidth: true
                    visible: parent.artistLinks.length > 1
                    entry: r.details
                    artistCredits: visible ? parent.artistLinks.slice(1) : []
                    fontSize: T.body - 1
                }
            }
        }
        Loader {
            Layout.preferredWidth: Math.round(r.textWidth * 0.32)
            Layout.minimumWidth: 0
            visible: r.wide && !r.albumRow
            active: visible
            sourceComponent: MediaCredits {
                entry: r.details
                showArtists: false
                showAlbum: true
                lines: 2
                fontSize: T.body - 1
            }
        }
        LabelText {
            visible: !r.compact && !r.isTrack
            text: T.kind(r.entry.kind)
            font.pixelSize: T.small
            color: T.dim
        }
        MediaActions {
            id: trailing
            entry: r.entry
            playInDetail: !r.compact
            reveal: r.revealActions
            showEnqueue: !r.compact && r.isTrack
            alwaysShowMenu: !r.compact
            duration: r.isTrack && (!r.compact || r.immersive && r.entry.duration) ? T.clock(r.entry.duration) : ""
        }
    }
    // In the place of the number. The whole row can be dragged, and this says so.
    ActionButton {
        objectName: "queueGrip"
        property bool mediaTarget: true
        visible: r.gripped
        x: r.immersive ? 0 : T.gap
        width: r.immersive ? T.margin * 0.75 : gutter.implicitWidth
        height: parent.height
        focusPolicy: Qt.NoFocus
        glyph: "grip-vertical"
        size: T.icon - 2
        tint: T.dim
        cursor: Qt.OpenHandCursor
        hint: qsTr("Drag to reorder · Alt+↑ or Alt+↓")
        Accessible.ignored: true
        opacity: 1
        background: null
    }
}
