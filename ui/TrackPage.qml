import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ListView {
    id: view
    property QtObject colors: T
    objectName: "trackPage"
    readonly property bool searching: n.page === "search"
    readonly property bool searchReady: searching && !n.loading && !n.searchFailed && count > 0
    function focusSearchResults() {
        if (!searchReady)
            return;
        if (currentIndex < 0)
            currentIndex = 0;
        forceActiveFocus();
    }
    readonly property bool mediaTarget: searchReady
    Keys.forwardTo: searchReady && currentItem && Window.window?.activeFocusItem === view
        ? [currentItem] : []
    // Keep the keyboard cursor between the toolbar and the player. The first row also brings back
    // the filters above it.
    highlightRangeMode: searchReady && activeFocus ? ListView.ApplyRange : ListView.NoHighlightRange
    preferredHighlightBegin: T.pageTop
    preferredHighlightEnd: height - T.pageBottom
    onCurrentIndexChanged: if (currentIndex === 0 && highlightRangeMode === ListView.ApplyRange)
        positionViewAtBeginning()
    readonly property bool playlistPage: n.page === "detail" && n.detail.kind === "playlist"
    readonly property bool readOnly: {
        const rights = playlistPage ? n.playlists.rights(n.detail.key) : n.playlists.none;
        return rights.known && !rights.tracks;
    }
    readonly property bool artistPage: n.page === "detail" && n.detail.kind === "artist"
    property var featured: n.detailHeader()
    function capturePosition() {
        const rail = headerItem?.albumList;
        return {offset: contentY - originY, index: currentIndex, count: count,
                railOffset: rail ? rail.contentX - rail.originX : 0};
    }
    function restorePosition(position) {
        forceLayout();
        cancelFlick();
        currentIndex = position.index >= 0 && position.index < count ? position.index : -1;
        contentY = originY + position.offset;
        returnToBounds();
        const rail = headerItem?.albumList;
        if (artistPage && rail) {
            rail.forceLayout();
            rail.contentX = rail.originX + position.railOffset;
            rail.returnToBounds();
        }
    }
    leftMargin: T.margin
    rightMargin: T.margin
    bottomMargin: T.pageBottom
    property real inner: width - 2 * T.margin
    model: catalog
    clip: true
    reuseItems: true
    ScrollBar.vertical: ThemeScrollBar {
        colors: view.colors
        topPadding: T.pageTop
    }
    ThemeScrollAnchor {
        view: view
        cellHeight: T.track
        inset: T.pageTop
    }
    // A linked credit or a wrapped title can change the height of the list header.
    HeaderAnchor { target: view }
    onModelChanged: Qt.callLater(positionViewAtBeginning)
    Component.onCompleted: Qt.callLater(positionViewAtBeginning)
    Connections {
        target: n
        function onNavigated() {
            Qt.callLater(view.positionViewAtBeginning);
        }
    }
    onAtYEndChanged: if (atYEnd && n.more && !n.loading)
        n.fetch()
    header: Column {
        property alias albumList: rail
        width: view.inner
        topPadding: T.pageTop
        spacing: T.pad
        Loader {
            width: parent.width
            active: view.searching
            visible: active
            sourceComponent: SearchHeader {}
        }
        RowLayout {
            visible: !!view.featured.title
            width: parent.width
            spacing: T.pad * 1.6
            Item {
                objectName: "featuredCover"
                Layout.preferredWidth: view.playlistPage
                    ? Math.min(T.compact ? 274 : 328, view.inner * 0.32, view.height * 0.37)
                    : Math.min(T.compact ? 220 : 265, view.inner * 0.29, view.height * 0.33)
                Layout.preferredHeight: Layout.preferredWidth
                clip: true
                MediaContext { entry: view.featured }
                Cover {
                    width: parent.width
                    art: view.featured.art || ""
                    round: view.artistPage
                }
            }
            ColumnLayout {
                objectName: "featuredDetails"
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignBottom
                spacing: T.gap
                LabelText {
                    visible: !view.playlistPage
                    color: view.colors.text
                    font.pixelSize: T.small
                    font.weight: Font.Bold
                    font.letterSpacing: 1.6
                    text: T.kind(view.featured.kind).toUpperCase()
                }
                LabelText {
                    Layout.fillWidth: true
                    color: view.colors.text
                    text: view.featured.title || ""
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    font.pixelSize: Math.max(T.heading, Math.min(T.title, view.inner / 18))
                    font.weight: Font.Bold
                }
                MediaCredits {
                    colors: view.colors
                    visible: !view.playlistPage
                    Layout.fillWidth: true
                    entry: view.featured
                    fontSize: T.body
                }
                LabelText {
                    visible: !!text
                    Layout.fillWidth: true
                    text: [catalog.count ? qsTr("%1 tracks").arg(catalog.count) : "",
                           view.playlistPage ? view.featured.artist : view.featured.year,
                           view.readOnly ? qsTr("Read-only") : ""].filter(Boolean).join("  ·  ")
                    color: view.colors.dim
                    font.pixelSize: T.small
                }
                RowLayout {
                    Layout.topMargin: T.gap
                    spacing: T.gap
                    ActionButton {
                        primary: true
                        pill: true
                        enabled: n.canPlay && (!view.artistPage || view.count > 0)
                        glyph: "play"
                        text: view.inner >= 440 ? "Lecture" : ""
                        hint: qsTr("Play")
                        onClicked: n.play(view.featured)
                    }
                    ActionButton {
                        pill: true
                        visible: n.canShuffle
                        enabled: !view.artistPage || view.count > 0
                        glyph: "shuffle"
                        hint: qsTr("Shuffle")
                        text: view.inner > 650 ? "Aléatoire" : ""
                        onClicked: n.play(view.featured, true)
                    }
                    MediaActions {
                        colors: view.colors
                        entry: view.featured
                        alwaysShowMenu: true
                    }
                }
            }
        }
        RowLayout {
            visible: rail.visible
            width: parent.width
            LabelText {
                color: view.colors.text
                text: qsTr("Albums")
                font.pixelSize: T.heading
                font.bold: true
                Layout.fillWidth: true
            }
            PanelButton {
                colors: view.colors
                glyph: "chevron-left"
                enabled: !rail.atXBeginning
                onClicked: rail.advance(-1)
            }
            PanelButton {
                colors: view.colors
                glyph: "chevron-right"
                enabled: !rail.atXEnd
                onClicked: rail.advance(1)
            }
        }
        ListView {
            id: rail
            function advance(direction) {
                if (T.fullMotion)
                    flick(-direction * 1600, 0);
                else
                    contentX = Math.max(originX, Math.min(originX + contentWidth - width,
                                        contentX + direction * (side + spacing)));
            }
            visible: view.artistPage && count > 0
            width: parent.width
            orientation: ListView.Horizontal
            clip: true
            spacing: T.pad
            property int columns: Math.max(2, Math.floor((width + spacing) / T.cardMinWidth))
            property real side: (width - (columns - 1) * spacing) / columns
            height: side + T.cardCaptionHeight
            model: albumRail
            delegate: AlbumCard {
                required property var modelData
                colors: view.colors
                width: rail.side
                height: rail.height
                entry: modelData
                onClicked: n.open(entry)
                onPlay: n.play(entry)
            }
        }
        LabelText {
            visible: !view.searching
            width: parent.width
            font.pixelSize: T.heading
            font.bold: true
            color: view.colors.text
            text: n.page === "detail" ? "Titres" : n.labels[n.page] || ""
        }
        Item {
            width: parent.width
            height: T.border
        }
    }
    delegate: Track {
        id: row
        required property var modelData
        required property int index
        colors: view.colors
        entry: modelData
        width: view.inner
        number: entry.kind === "track" && !view.searching ? index + 1 : 0
        alternate: index % 2 === 0
        current: entry.key === n.now.key && !!entry.key
        onClicked: n.open(entry)
        Rectangle {
            anchors.fill: parent
            visible: view.searchReady && view.activeFocus && row.ListView.isCurrentItem
            radius: T.radius
            color: "transparent"
            border.color: view.colors.focusRing
            border.width: T.border
        }
    }
    footer: LabelText {
        width: view.inner
        height: view.searching ? 0 : T.track
        visible: !view.searching
        color: view.colors.dim
        text: n.loading ? "Chargement…" : view.count ? "" : !sourceSession.connected && !n.demo ? "Connectez une source dans les réglages." : "Aucun morceau"
    }
}
