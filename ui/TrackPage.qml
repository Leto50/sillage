import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ListView {
    id: view
    objectName: "trackPage"
    property bool home: n.page === "home"
    readonly property bool searching: n.page === "search"
    readonly property bool searchReady: searching && !n.loading && !n.searchFailed && count > 0
    function focusSearchResults() {
        if (!searchReady)
            return;
        if (currentIndex < 0)
            currentIndex = 0;
        forceActiveFocus();
    }
    Keys.onPressed: event => {
        if (searchReady && currentItem && (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)) {
            event.accepted = true;
            n.open(currentItem.entry);
        }
    }
    readonly property bool playlistPage: n.page === "detail" && n.detail.kind === "playlist"
    readonly property bool artistPage: n.page === "detail" && n.detail.kind === "artist"
    property var featured: home ? catalog.first : n.detailHeader()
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
        if ((home || artistPage) && rail) {
            rail.forceLayout();
            rail.contentX = rail.originX + position.railOffset;
            rail.returnToBounds();
        }
    }
    leftMargin: T.margin
    rightMargin: T.margin
    topMargin: T.pageTop
    bottomMargin: T.pageBottom
    property real inner: width - 2 * T.margin
    model: home ? homeTracks : catalog
    clip: true
    reuseItems: true
    ScrollBar.vertical: ThemeScrollBar {}
    ThemeScrollAnchor {
        view: view
        cellHeight: T.track
    }
    onModelChanged: Qt.callLater(positionViewAtBeginning)
    Component.onCompleted: Qt.callLater(positionViewAtBeginning)
    Connections {
        target: n
        function onNavigated() {
            Qt.callLater(view.positionViewAtBeginning);
        }
    }
    onAtYEndChanged: if (atYEnd && !home && n.more && !n.loading)
        n.fetch()
    header: Column {
        property alias albumList: rail
        onHeightChanged: if (view.contentY <= 0)
            view.contentY = y - view.topMargin
        onYChanged: if (view.contentY <= 0)
            view.contentY = y - view.topMargin
        width: view.inner
        spacing: T.pad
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
                    MouseArea {
                        anchors.fill: parent
                        enabled: view.home && !!view.featured.key
                        cursorShape: Qt.PointingHandCursor
                        onClicked: n.open(view.featured)
                    }
                }
            }
            ColumnLayout {
                objectName: "featuredDetails"
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignBottom
                spacing: T.gap
                LabelText {
                    visible: !view.playlistPage
                    color: T.text
                    font.pixelSize: T.small
                    font.weight: Font.Bold
                    font.letterSpacing: 1.6
                    text: view.home ? "À L’AFFICHE" : T.kind(view.featured.kind).toUpperCase()
                }
                Loader {
                    Layout.fillWidth: true
                    sourceComponent: view.home ? linkedTitle : detailTitle
                    Component {
                        id: linkedTitle
                        MediaLink {
                            text: view.featured.title || ""
                            lines: 2
                            tint: T.text
                            font.pixelSize: Math.min(T.title, view.inner / 18)
                            font.weight: Font.ExtraBold
                            onClicked: n.open(view.featured)
                        }
                    }
                    Component {
                        id: detailTitle
                        LabelText {
                            text: view.featured.title || ""
                            textFormat: Text.PlainText
                            wrapMode: Text.Wrap
                            maximumLineCount: 2
                            font.pixelSize: Math.min(T.title, view.inner / 18)
                            font.weight: Font.ExtraBold
                        }
                    }
                }
                MediaCredits {
                    visible: !view.playlistPage
                    Layout.fillWidth: true
                    entry: view.featured
                }
                LabelText {
                    visible: !!text
                    Layout.fillWidth: true
                    text: [!view.home && catalog.count ? qsTr("%1 tracks").arg(catalog.count) : "",
                           view.playlistPage ? view.featured.artist : view.featured.year].filter(Boolean).join("  ·  ")
                    color: T.dim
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
                        text: "Lecture"
                        onClicked: n.play(view.featured)
                    }
                    ActionButton {
                        pill: true
                        visible: n.canShuffle
                        enabled: !view.artistPage || view.count > 0
                        glyph: "shuffle"
                        text: view.inner > 650 ? "Aléatoire" : ""
                        onClicked: n.play(view.featured, true)
                    }
                    MediaActions {
                        entry: view.featured
                        reveal: true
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
                enabled: !rail.atXBeginning
                onClicked: rail.advance(-1)
            }
            ActionButton {
                glyph: "chevron-right"
                enabled: !rail.atXEnd
                onClicked: rail.advance(1)
            }
            ActionButton {
                visible: view.home
                text: "Tout voir"
                tint: T.accent
                onClicked: n.visit("albums")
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
            visible: (view.home || view.artistPage) && count > 0
            width: parent.width
            orientation: ListView.Horizontal
            clip: true
            spacing: T.pad
            property int columns: Math.max(3, Math.floor((width + spacing) / T.cardMinWidth))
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
            width: parent.width
            font.pixelSize: T.heading
            font.bold: true
            text: view.home ? "Morceaux" : view.searching && n.searchResultsQuery ? "Résultats pour « " + n.searchResultsQuery + " »" : n.page === "detail" ? "Titres" : n.labels[n.page] || ""
        }
        LabelText {
            visible: view.searching
            width: parent.width
            height: T.track
            color: T.dim
            text: !n.query ? "Saisissez une recherche." :
                n.loading ? "Recherche de « " + n.query + " »…" :
                n.searchFailed ? "La recherche a échoué. Appuyez sur Entrée pour réessayer." :
                view.count ? "" : "Aucun résultat"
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
        alternate: index % 2 === 0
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
