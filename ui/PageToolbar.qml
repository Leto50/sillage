import QtQuick

// The page scrolls behind these buttons. Their three groups are glass, and nothing else marks the
// row: the page stays fully visible between them.
Item {
    id: bar
    objectName: "pageToolbar"
    required property Item page
    required property QtObject colors
    // The width that an open panel covers on the right.
    required property real covered
    readonly property bool accelerated: GraphicsInfo.api !== GraphicsInfo.Software
        && GraphicsInfo.api !== GraphicsInfo.Unknown && GraphicsInfo.api !== GraphicsInfo.Null
        && blurred.status !== ShaderEffect.Error
    readonly property bool frosted: accelerated && T.theme.blur
    height: T.gap + T.row + 4 * T.border

    // One small view of the page serves every group. It is drawn again only when the page changes.
    ShaderEffectSource {
        id: strip
        sourceItem: bar.frosted && bar.visible ? bar.page : null
        // The rim of the glass bends a little of what lies below it into view.
        sourceRect: Qt.rect(0, 0, bar.width, bar.height + T.pad)
        textureSize: Qt.size(Math.ceil(sourceRect.width), Math.ceil(sourceRect.height))
        visible: false
        mipmap: true
        smooth: true
    }
    ShaderEffect {
        id: blurred
        readonly property real reach: 4.5
        visible: false
        width: Math.ceil(strip.sourceRect.width / 6)
        height: Math.ceil(strip.sourceRect.height / 6)
        fragmentShader: "qrc:/shaders/frost.frag.qsb"
        property var page: strip
        property vector2d gap: Qt.vector2d(reach / Math.max(1, strip.sourceRect.width),
                                           reach / strip.sourceRect.height)
        // Switching the layer off and on again would leave the glass with a stale, black texture.
        // It costs nothing while no source feeds it.
        layer.enabled: bar.accelerated
        layer.textureSize: Qt.size(width, height)
        layer.smooth: true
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
            property var frost: blurred
            property real radius: T.pill
            property real pageLuminance: bar.colors.pageLuminance
            property size extent: Qt.size(width, height)
            property rect place: Qt.rect(group.x / Math.max(1, strip.sourceRect.width),
                                         group.y / strip.sourceRect.height,
                                         width / Math.max(1, strip.sourceRect.width),
                                         height / strip.sourceRect.height)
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
            spacing: 2 * T.border
        }
    }

    Group {
        x: T.pad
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
        x: (modes.visible ? modes.x - T.gap : bar.width - T.pad - bar.covered) - width
        visible: n.page !== "settings"
        PanelButton {
            colors: bar.colors
            objectName: "refreshPage"
            glyph: "refresh-cw"
            hint: "Actualiser"
            onClicked: n.refresh()
        }
    }
    Group {
        id: modes
        x: bar.width - T.pad - bar.covered - width
        visible: n.canOutput || n.canQueue || n.canLyrics
        PanelButton {
            colors: bar.colors
            objectName: "toggleOutputs"
            visible: n.canOutput
            glyph: "monitor"
            hint: "Lecteurs"
            active: n.panel && n.outputs && !n.lyricsPanel
            onClicked: n.showPanel(true)
        }
        PanelButton {
            colors: bar.colors
            objectName: "toggleQueue"
            visible: n.canQueue
            glyph: "audio-lines"
            hint: "File d’attente"
            active: n.panel && !n.outputs && !n.lyricsPanel
            onClicked: n.showPanel(false)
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
