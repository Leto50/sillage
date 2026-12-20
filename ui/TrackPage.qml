import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ListView {
    id: view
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
    ScrollBar.vertical: ThemeScrollBar {}
    ThemeScrollAnchor {
        view: view
        cellHeight: T.track
    }
    // Linked details reuse this list. Keep the top anchored when late credits grow the header.
    property real previousOrigin: 0
    onOriginYChanged: {
        if (headerItem && !moving && contentY === previousOrigin)
            contentY = originY;
        previousOrigin = originY;
    }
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
            spacing: T.pad
            Item {
                objectName: "featuredCover"
                Layout.preferredWidth: Math.min(T.compact ? 318 : 390,
                    view.inner * 0.42, (view.height + T.pageTop) * 0.42)
                Layout.preferredHeight: Layout.preferredWidth
                clip: true
                MediaContext { entry: view.featured }
                Portrait {
                    anchors.fill: parent
                    art: view.featured.art || ""
                }
            }
            ColumnLayout {
                objectName: "featuredDetails"
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                spacing: T.gap
                LabelText {
                    visible: !view.playlistPage
                    color: T.dim
                    font.pixelSize: T.small
                    font.weight: Font.Bold
                    font.letterSpacing: 1
                    text: T.kind(view.featured.kind).toUpperCase()
                }
                LabelText {
                    Layout.fillWidth: true
                    text: view.featured.title || ""
                    textFormat: Text.PlainText
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    font.pixelSize: Math.max(T.heading, Math.min(T.title + 16, view.inner / 16))
                    font.weight: Font.ExtraBold
                }
                MediaCredits {
                    visible: !view.playlistPage
                    Layout.fillWidth: true
                    entry: view.featured
                    fontSize: T.body + 3
                }
                LabelText {
                    visible: !!text
                    Layout.fillWidth: true
                    text: [catalog.count ? qsTr("%1 tracks").arg(catalog.count) : "",
                           view.playlistPage ? view.featured.artist : view.featured.year,
                           view.readOnly ? qsTr("Read-only") : ""].filter(Boolean).join("  ·  ")
                    color: T.dim
                    font.pixelSize: T.small
                }
                RowLayout {
                    Layout.topMargin: T.gap
                    spacing: T.gap
                    ActionButton {
                        playback: true
                        pill: true
                        enabled: n.canPlay && (!view.artistPage || catalog.count > 0)
                        glyph: "play"
                        text: view.inner > 520 ? "Lecture" : ""
                        hint: qsTr("Play")
                        onClicked: n.play(view.featured)
                    }
                    ActionButton {
                        pill: true
                        visible: n.canShuffle
                        enabled: !view.artistPage || catalog.count > 0
                        glyph: "shuffle"
                        hint: qsTr("Shuffle")
                        text: view.inner > 780 ? "Aléatoire" : ""
                        onClicked: n.play(view.featured, true)
                    }
                    MediaActions {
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
                text: qsTr("Albums")
                font.pixelSize: T.heading
                font.bold: true
                Layout.fillWidth: true
            }
            ActionButton {
                glyph: "chevron-left"
                hint: qsTr("Previous albums")
                enabled: !rail.atXBeginning
                onClicked: rail.advance(-1)
            }
            ActionButton {
                glyph: "chevron-right"
                hint: qsTr("Next albums")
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
            font.pixelSize: n.page === "detail" ? T.heading : T.pageTitle
            font.bold: true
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
        entry: modelData
        width: view.inner
        number: entry.kind === "track" && !view.searching ? index + 1 : 0
        albumRow: n.page === "detail" && view.featured.kind === "album" && entry.kind === "track"
        alternate: !albumRow && index % 2 === 0
        current: entry.key === n.now.key && !!entry.key
        onClicked: n.open(entry)
        Rectangle {
            anchors.fill: parent
            visible: view.searchReady && view.activeFocus && row.ListView.isCurrentItem
            radius: T.radius
            color: "transparent"
            border.color: T.focusRing
            border.width: T.border
        }
    }
    footer: LabelText {
        width: view.inner
        height: view.searching ? 0 : T.track
        visible: !view.searching
        color: T.dim
        text: n.loading ? "Chargement…" : view.count ? "" : !sourceSession.connected && !n.demo ? "Connectez une source dans les réglages." : "Aucun morceau"
    }
}
