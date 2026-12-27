import QtQuick

// The page scrolls behind these buttons. Their groups are glass, and nothing else marks the row: the
// page stays fully visible between them. Those on the right open the column below them.
Item {
    id: bar
    objectName: "pageToolbar"
    required property Item page
    required property QtObject colors
    // The width that an open panel covers on the right.
    required property real covered
    readonly property bool frosted: backdrop.able && T.theme.blur
    // The row between the groups on the left and those on the right.
    readonly property rect freeRow: {
        const from = places.hidden ? 0 : places.x + places.width;
        const others = [refresher, finder, modes].filter(group => group.visible).map(group => group.x);
        return Qt.rect(from, T.gap, Math.min(width - covered, ...others) - from, height - T.gap);
    }
    // The keyboard goes from the search of the list to what it found, or back to the page.
    signal resultsRequested
    signal finished
    height: T.gap + T.row + 4 * T.border

    // One small view of the page serves every group.
    Frost {
        id: backdrop
        source: bar.frosted && bar.visible ? bar.page : null
        // The rim of the glass bends a little of what lies below it into view.
        area: Qt.rect(0, 0, bar.width, bar.height + T.pad)
    }

    component Group: Item {
        id: group
        default property alias buttons: row.data
        readonly property bool glass: bar.frosted && pane.status !== ShaderEffect.Error
        y: T.gap
        width: row.width + 4 * T.border
        height: T.row + 4 * T.border
        // The page must not react through the gaps or through a disabled button. Scrolling may.
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.AllButtons
            hoverEnabled: true
        }
        ShaderEffect {
            id: pane
            anchors.fill: parent
            visible: group.glass
            fragmentShader: "qrc:/shaders/glass.frag.qsb"
            property var frost: backdrop.picture
            property real radius: T.pill
            property real rise: 0
            property real room: 0
            property real pageLuminance: bar.colors.pageLuminance
            property size extent: Qt.size(width, height)
            property rect place: Qt.rect(group.x / Math.max(1, backdrop.area.width),
                                         group.y / backdrop.area.height,
                                         width / Math.max(1, backdrop.area.width),
                                         height / backdrop.area.height)
            property color base: bar.colors.bg
        }
        // Without blur, a solid fill keeps the icons readable over the page.
        Rectangle {
            anchors.fill: parent
            visible: !group.glass
            radius: T.pill
            color: bar.colors.raised
            border.color: Qt.alpha(bar.colors.text, 0.13)
            border.width: T.border
        }
        Row {
            id: row
            x: 2 * T.border
            y: x
            spacing: T.apart
        }
    }

    Group {
        id: places
        // A narrow page has no room for them beside the open field.
        readonly property bool hidden: finder.visible && n.list.searching && finder.room < 180
        x: T.pad
        enabled: !hidden
        visible: opacity > 0
        opacity: hidden ? 0 : 1
        Behavior on opacity {
            enabled: T.fast > 0
            NumberAnimation { duration: T.fast }
        }
        PanelButton {
            colors: bar.colors
            objectName: "toggleSidebar"
            glyph: "panel-left"
            hint: "Barre latérale"
            onClicked: T.showSidebar = !T.showSidebar
        }
        Rectangle {
            width: T.border
            height: T.icon
            y: (T.row - height) / 2
            color: Qt.alpha(bar.colors.text, 0.16)
        }
        PanelButton {
            colors: bar.colors
            objectName: "goBack"
            glyph: "chevron-left"
            enabled: n.history.length > 0
            hint: "Précédent"
            onClicked: n.back(false)
        }
        PanelButton {
            colors: bar.colors
            objectName: "goForward"
            glyph: "chevron-right"
            enabled: n.future.length > 0
            hint: "Suivant"
            onClicked: n.back(true)
        }
    }
    Group {
        id: refresher
        x: (modes.visible ? modes.x - T.gap : bar.width - T.pad - bar.covered) - width
        // The other pages follow the library by themselves.
        visible: n.page === "home"
        PanelButton {
            colors: bar.colors
            objectName: "refreshPage"
            glyph: "refresh-cw"
            hint: "Actualiser"
            onClicked: n.refresh()
        }
    }
    Group {
        id: finder
        readonly property real end: modes.visible ? modes.x - T.gap : bar.width - T.pad - bar.covered
        // Beside the buttons on the left.
        readonly property real room: end - 4 * T.border - (places.x + places.width + T.gap)
        x: end - width
        visible: n.list.searchable
        ListSearch {
            colors: bar.colors
            room: places.hidden ? finder.end - 4 * T.border - T.pad : finder.room
            onResultsRequested: bar.resultsRequested()
            onFinished: bar.finished()
        }
    }
    Group {
        id: modes
        x: bar.width - T.pad - bar.covered - width
        visible: n.canQueue || n.canLyrics
        PanelButton {
            colors: bar.colors
            objectName: "toggleQueue"
            visible: n.canQueue
            glyph: "audio-lines"
            hint: "File d’attente"
            active: n.panel && !n.lyricsPanel
            onClicked: n.showQueue()
        }
        PanelButton {
            colors: bar.colors
            objectName: "toggleLyrics"
            visible: n.canLyrics
            glyph: "mic-vocal"
            hint: qsTr("Lyrics")
            active: n.panel && n.lyricsPanel
            onClicked: n.showLyrics()
        }
    }
}
