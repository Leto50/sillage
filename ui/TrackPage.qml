import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ListView {
    id: view
    objectName: "trackPage"
    property bool home: n.page === "home"
    property var featured: home ? catalog.first : n.detail
    leftMargin: T.margin
    rightMargin: T.margin
    topMargin: T.track + T.pad
    bottomMargin: T.dock + T.margin
    property real inner: width - 2 * T.margin
    model: home ? homeTracks : catalog
    clip: true
    reuseItems: true
    ScrollBar.vertical: ScrollBar {}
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
                Layout.preferredWidth: Math.min(265, view.inner * 0.29, view.height * 0.33)
                Layout.preferredHeight: Layout.preferredWidth
                clip: true
                Cover {
                    width: parent.width
                    art: view.featured.art || ""
                    TapHandler {
                        enabled: view.home
                        onTapped: n.open(view.featured)
                    }
                }
            }
            ColumnLayout {
                objectName: "featuredDetails"
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignBottom
                spacing: T.gap
                LabelText {
                    color: T.text
                    font.pixelSize: T.small
                    font.weight: Font.Bold
                    font.letterSpacing: 1.6
                    text: view.home ? "À L’AFFICHE" : T.kind(view.featured.kind).toUpperCase()
                }
                LabelText {
                    Layout.fillWidth: true
                    text: view.featured.title || ""
                    font.pixelSize: Math.min(T.title, view.inner / 18)
                    font.weight: Font.ExtraBold
                    font.letterSpacing: -1
                    TapHandler {
                        enabled: view.home
                        onTapped: n.open(view.featured)
                    }
                }
                LabelText {
                    Layout.fillWidth: true
                    text: [view.featured.artist, view.featured.year, !view.home && catalog.count ? catalog.count + " morceaux" : ""].filter(Boolean).join("   ·   ")
                    font.weight: Font.DemiBold
                }
                RowLayout {
                    Layout.topMargin: T.gap
                    spacing: T.gap
                    ActionButton {
                        primary: true
                        pill: true
                        enabled: n.canPlay
                        glyph: "play"
                        text: "Lecture"
                        onClicked: n.play(view.featured)
                    }
                    ActionButton {
                        pill: true
                        visible: n.canShuffle
                        glyph: "shuffle"
                        text: view.inner > 650 ? "Aléatoire" : ""
                        onClicked: n.play(view.featured, true)
                    }
                    ActionButton {
                        visible: view.home
                        pill: true
                        glyph: "chevron-right"
                        hint: "Voir l’album"
                        onClicked: n.open(view.featured)
                    }
                }
            }
        }
        RowLayout {
            visible: view.home && catalog.count > 1
            width: parent.width
            LabelText {
                text: "Albums"
                font.pixelSize: T.heading
                font.bold: true
                Layout.fillWidth: true
            }
            ActionButton {
                glyph: "chevron-left"
                enabled: !rail.atXBeginning
                onClicked: rail.flick(1600, 0)
            }
            ActionButton {
                glyph: "chevron-right"
                enabled: !rail.atXEnd
                onClicked: rail.flick(-1600, 0)
            }
            ActionButton {
                text: "Tout voir"
                tint: T.accent
                onClicked: n.visit("albums")
            }
        }
        ListView {
            id: rail
            visible: view.home && count > 0
            width: parent.width
            orientation: ListView.Horizontal
            clip: true
            spacing: T.pad
            property int columns: Math.max(3, Math.floor(width / 154))
            property real side: (width - (columns - 1) * spacing) / columns
            height: side + T.track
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
            text: view.home ? "Morceaux" : n.page === "search" ? "Résultats pour « " + n.query + " »" : n.page === "detail" ? "Titres" : n.labels[n.page] || ""
        }
        Item {
            width: parent.width
            height: T.border
        }
    }
    delegate: Track {
        required property var modelData
        required property int index
        entry: modelData
        width: view.inner
        number: n.page === "detail" ? index + 1 : 0
        current: entry.key === n.now.key && !!entry.key
        onClicked: n.open(entry)
        onMenuRequested: mediaMenu.showFor(entry)
    }
    footer: LabelText {
        width: view.inner
        height: T.track
        color: T.dim
        text: n.loading ? "Chargement…" : view.count ? "" : n.page === "search" ? "Aucun résultat" : !sourceSession.connected && !n.demo ? "Connectez une source dans les réglages." : "Aucun morceau"
    }
}
