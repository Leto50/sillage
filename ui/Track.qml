import QtQuick
import QtQuick.Layouts

Rectangle {
    id: r
    objectName: "mediaRow"
    required property var entry
    property int number: 0
    property bool current: false
    property bool compact: false
    property bool upcoming: false
    readonly property bool mediaTarget: true
    readonly property bool actionable: n.canPlay || n.canBrowse && entry.kind !== "track"
    readonly property bool showCreditsInColumns: !compact && entry.kind === "track" && width >= 700
    readonly property bool revealActions: hover.hovered || activeFocus
    readonly property var details: n.withMediaDetails(entry)
    signal clicked
    height: T.track
    radius: T.radius
    color: hover.hovered || current ? T.hover : "transparent"
    border.width: activeFocus ? T.border : 0
    border.color: T.focusRing
    activeFocusOnTab: actionable
    Accessible.role: entry.kind === "track" ? Accessible.Button : Accessible.Link
    Accessible.name: entry.title || ""
    Accessible.onPressAction: if (actionable) r.clicked()
    Keys.onReturnPressed: if (actionable) r.clicked()
    Keys.onEnterPressed: if (actionable) r.clicked()
    Keys.onSpacePressed: if (actionable) r.clicked()
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Menu || (event.key === Qt.Key_F10 && event.modifiers === Qt.ShiftModifier)) {
            event.accepted = true;
            mediaMenu.showFor(entry, r);
        }
    }
    Behavior on color {
        enabled: T.fast > 0
        ColorAnimation {
            duration: T.fast
            easing.type: T.curve
        }
    }
    HoverHandler {
        id: hover
    }
    MouseArea {
        anchors.fill: parent
        enabled: r.actionable
        cursorShape: Qt.PointingHandCursor
        onClicked: r.clicked()
    }
    MediaContext { entry: r.entry }
    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: T.gap
        anchors.rightMargin: T.gap
        spacing: T.gap
        LabelText {
            visible: r.number > 0
            Layout.preferredWidth: T.pad * 1.5
            text: r.number
            color: T.dim
            horizontalAlignment: Text.AlignHCenter
            font.pixelSize: T.small
        }
        Item {
            Layout.preferredWidth: T.row
            Layout.preferredHeight: T.row
            Cover {
                width: parent.width
                art: r.entry.art || ""
            }
            MouseArea {
                objectName: "trackCover"
                anchors.fill: parent
                enabled: n.canBrowse && !!r.details.album?.key
                cursorShape: Qt.PointingHandCursor
                onClicked: n.open(r.details.album)
            }
            ActionButton {
                objectName: "trackPlayShortcut"
                property bool mediaTarget: true
                anchors.centerIn: parent
                width: T.row * 0.66
                height: width
                size: Math.max(12, T.icon - 3)
                visible: n.canPlay && r.entry.kind === "track"
                opacity: r.revealActions || hovered || activeFocus ? 1 : 0
                pill: true
                glyph: "play"
                hint: qsTr("Play track")
                onClicked: r.clicked()
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.preferredWidth: r.showCreditsInColumns ? r.width * 0.30 : implicitWidth
            spacing: 0
            LabelText {
                Layout.fillWidth: true
                text: r.entry.title || qsTr("Untitled")
                color: r.current ? T.accent : T.text
                font.weight: Font.DemiBold
                font.pixelSize: r.compact ? T.small : T.body
            }
            Loader {
                Layout.fillWidth: true
                visible: !r.showCreditsInColumns
                active: visible
                sourceComponent: MediaCredits {
                    entry: r.details
                    fallback: T.kind(r.entry.kind)
                    showAlbum: true
                }
            }
        }
        Loader {
            Layout.fillWidth: true
            Layout.preferredWidth: r.width * 0.21
            Layout.minimumWidth: 0
            visible: r.showCreditsInColumns
            active: visible
            sourceComponent: MediaCredits { entry: r.details }
        }
        Loader {
            Layout.fillWidth: true
            Layout.preferredWidth: r.width * 0.23
            Layout.minimumWidth: 0
            visible: r.showCreditsInColumns
            active: visible
            sourceComponent: MediaCredits {
                entry: r.details
                showArtists: false
                showAlbum: true
            }
        }
        LabelText {
            visible: !r.compact
            Layout.preferredWidth: r.entry.kind === "track" ? T.row : implicitWidth
            horizontalAlignment: Text.AlignRight
            text: r.entry.kind === "track" ? T.clock(r.entry.duration) : T.kind(r.entry.kind)
            font.pixelSize: T.small
            color: T.dim
        }
        MediaActions {
            entry: r.entry
            reveal: r.revealActions
            remove: r.upcoming && n.canRemove(r.entry)
            showFavorite: !r.compact && r.entry.kind === "track" && n.hasFavorites
            showEnqueue: !r.compact && r.entry.kind === "track"
            alwaysShowMenu: !r.compact
        }
    }
}
