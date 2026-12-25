import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// A playable broadcast, with the same menu and keyboard access as a library card. The first one of
// a row is wide. In a small space they are all low strips.
Button {
    id: card
    objectName: "stationCard"
    property QtObject colors: T
    required property var entry
    required property bool compact
    required property bool lead
    readonly property bool mediaTarget: true
    readonly property bool playable: n.canOpen(entry)
    readonly property bool held: n.isCurrent(entry)
    readonly property bool reveal: hovered || visualFocus || context.focusWithin
    readonly property int inset: Math.round(height * (lead ? 0.101 : 0.074))
    readonly property real corner: compact ? T.cardRadius - 2 : T.cardRadius + 2
    padding: 0
    focusPolicy: playable || context.enabled ? Qt.TabFocus : Qt.NoFocus
    Accessible.name: !playable ? entry.title : (!held || !n.playing ? qsTr("Play %1")
        : n.canPause ? qsTr("Pause %1") : qsTr("Stop %1")).arg(entry.title)
    Keys.forwardTo: [context]
    Keys.onReturnPressed: clicked()
    Keys.onEnterPressed: clicked()
    onClicked: if (playable) n.open(entry)
    // The second press of a double click would pause what the first one started.
    onDoubleClicked: {}
    ToolTip.visible: hovered && !!words.item?.cut
    ToolTip.text: entry.title
    ToolTip.delay: T.tooltipDelay
    HoverHandler { cursorShape: card.playable ? Qt.PointingHandCursor : undefined }
    MediaContext { id: context; entry: card.entry }

    background: Item {
        StationArt {
            anchors.fill: parent
            art: card.entry.art || ""
            form: card.compact ? StationArt.Strip : card.lead ? StationArt.Wide : StationArt.Tile
            radius: card.corner
            lit: card.reveal
            label: Qt.rect(words.x, words.y, words.item?.label?.width ?? 0, words.item?.label?.height ?? 0)
        }
        Rectangle {
            anchors.fill: parent
            visible: card.visualFocus
            radius: card.corner
            color: "transparent"
            border.color: card.colors.focusRing
            border.width: T.focusWidth
        }
    }

    contentItem: Item {
        Loader {
            id: words
            x: card.compact ? card.height + (T.tight ? 9 : 12) : card.inset
            y: card.compact || card.lead ? Math.round((card.height - height) / 2)
                : card.height - height - card.inset
            // The name wraps before it reaches the artwork of the wide card.
            width: card.lead ? card.width * 0.47 - x
                : card.width - x - (!card.compact ? card.inset : T.tight ? 5 : T.gap)
            sourceComponent: card.compact ? strip : card.lead ? wide : tile
        }
        // Always over the artwork, so that the text stays put. A strip has room for the menu only,
        // and plays when clicked anywhere else.
        RowLayout {
            x: card.compact ? Math.round((card.height - width) / 2) : parent.width - width - T.gap
            y: card.compact ? Math.round((card.height - height) / 2) : T.gap
            spacing: T.gap
            PlayButton {
                entry: card.entry
                below: card.background
                revealed: !card.compact && !card.lead && card.playable && card.reveal
                focusPolicy: Qt.NoFocus
            }
            CoverMenu {
                entry: card.entry
                below: card.background
                revealed: card.reveal
            }
        }
    }

    component Kind: Row {
        spacing: 6
        ActionButton {
            enabled: false
            opacity: 0.9
            rightPadding: 0
            width: size
            height: parent.height
            size: 16
            glyph: "audio-lines"
            tint: T.onDark.text
            background: null
            Accessible.ignored: true
        }
        LabelText {
            objectName: "stationKind"
            text: T.kind(card.entry.kind)
            color: T.onDark.text
            opacity: 0.9
            font.pixelSize: card.height > 214 ? 14 : 13
            font.weight: Font.Medium
        }
    }

    Component {
        id: strip
        Column {
            readonly property bool cut: name.truncated
            LabelText {
                id: name
                objectName: "stationName"
                width: parent.width
                text: card.entry.title
                textFormat: Text.PlainText
                color: T.onDark.text
                font.pixelSize: T.cardTitle
                font.weight: T.semibold
                // Before it is cut, a long name takes a second line, or a smaller size in a low strip.
                wrapMode: T.tight ? Text.NoWrap : Text.Wrap
                maximumLineCount: T.tight ? 1 : 2
                fontSizeMode: T.tight ? Text.HorizontalFit : Text.FixedSize
                minimumPixelSize: T.cardTitle - 2
            }
            LabelText {
                objectName: "stationKind"
                width: parent.width
                text: T.kind(card.entry.kind)
                color: T.onDark.dim
                font.pixelSize: T.cardCredit
            }
        }
    }
    Component {
        id: tile
        Column {
            readonly property bool cut: name.truncated
            readonly property alias label: kind
            spacing: 2
            Kind { id: kind }
            LabelText {
                id: name
                objectName: "stationName"
                width: parent.width
                text: card.entry.title
                textFormat: Text.PlainText
                color: T.onDark.text
                font.pixelSize: Math.max(16, Math.min(21, Math.round(card.height * 0.084)))
                font.weight: Font.Bold
                font.letterSpacing: -0.43
            }
        }
    }
    Component {
        id: wide
        Column {
            id: column
            readonly property bool cut: name.truncated
            readonly property int size: Math.max(30, Math.min(49, Math.floor(card.height * 0.176)))
            readonly property int pause: Math.round(card.height * 0.081)
            // Large lines are set tighter than the height that each family suggests.
            readonly property real line: 1.04 * size
            readonly property real slack: Math.max(0, metrics.height - line)
            FontMetrics { id: metrics; font: name.font }
            Kind { id: kind }
            Item { width: 1; height: 5 }
            // A long name takes a third line, then a smaller size, and is cut last.
            Item {
                width: parent.width
                height: name.contentHeight - column.slack
                LabelText {
                    id: name
                    objectName: "stationName"
                    y: -column.slack / 2
                    width: parent.width
                    height: card.height - 2 * card.inset - kind.height - 5 - column.pause
                        - listen.height + column.slack
                    text: card.entry.title
                    textFormat: Text.PlainText
                    color: T.onDark.text
                    font.pixelSize: column.size
                    font.weight: Font.Bold
                    font.letterSpacing: -1.6
                    fontSizeMode: Text.Fit
                    minimumPixelSize: Math.round(column.size * 0.62)
                    wrapMode: Text.WordWrap
                    lineHeight: column.line / Math.max(1, metrics.height)
                    verticalAlignment: Text.AlignTop
                }
            }
            Item { width: 1; height: column.pause; visible: card.playable }
            PlayButton {
                id: listen
                entry: card.entry
                revealed: card.playable
                implicitWidth: implicitContentWidth + 30
                implicitHeight: card.height > 215 ? 36 : 32
                fill: T.onDark.text
                tint: T.onLight.text
                text: !held || !n.playing ? qsTr("Listen") : n.canPause ? qsTr("Pause") : qsTr("Stop")
                hint: ""
                spacing: 6
                font.weight: Font.Bold
                focusPolicy: Qt.NoFocus
            }
        }
    }
}
