import Sillage 1.0
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Demo.js" as Demo

// One song: who made it, the albums it appears on, its audio analysis and the editions behind it.
Flickable {
    id: page
    property QtObject colors: T
    objectName: "trackDetail"
    // The row that opened the page, completed by the source's full description when it arrives.
    readonly property var entry: {
        // Navigation changes the subject before it replaces this page.
        const base = n.detail.kind === "track" ? n.detail : ({});
        if (n.demo || !base.key)
            return Object.assign({sources: Demo.sources(base)}, base);
        player.detailsRevision;
        const resolved = player.resolvedMedia(base.key);
        const merged = Object.assign({}, base);
        for (const field in resolved) {
            const value = resolved[field];
            const empty = value === undefined || value === null || value === "" || value === 0
                || (Array.isArray(value) && !value.length) || (field === "album" && !value.key);
            if (!empty && field !== "key")
                merged[field] = value;
        }
        return merged;
    }
    readonly property bool current: !!entry.key && entry.key === n.now.key
    readonly property real inner: width - 2 * T.margin
    readonly property bool shown: visible && Window.visibility !== Window.Minimized
        && Window.visibility !== Window.Hidden
    readonly property bool analyzable: n.demo || trackAnalysis.status !== Analysis.Unsupported
        || trackAnalysis.waveformStatus !== Analysis.Unsupported
    readonly property real position: current ? (n.demo ? 62 : player.position) : 0

    // The source's description carries the identifiers that name the recording without a guess.
    // A source that does not answer soon still gets a search by title.
    property string waitedKey: ""
    readonly property string subject: entry.key || ""
    readonly property var artists: {
        player.detailsRevision;
        return (entry.artists || []).filter(artist => artist.title).map(artist => Object.assign({}, artist, {
            art: n.demo ? entry.art : artist.key ? player.resolvedMedia(artist.key).art || "" : ""
        }));
    }
    readonly property string artistKeys: n.demo ? "" : artists.map(artist => artist.key || "").join("\n")
    readonly property string released: {
        const date = entry.releaseDate ? new Date(entry.releaseDate + "T00:00:00") : null;
        return date && !isNaN(date) ? date.toLocaleDateString(Qt.locale(), Locale.ShortFormat) : entry.year || "";
    }

    function credit() {
        if (n.demo)
            songCredits.preview(Demo.credits(entry));
        else if (!entry.key || waitedKey === entry.key || player.resolvedMedia(entry.key).key)
            songCredits.inspect(entry);
        else
            songCredits.inspect({});
    }
    function describeArtists() {
        for (const key of artistKeys.split("\n").filter(Boolean))
            if (!player.resolvedMedia(key).key)
                player.resolveMedia(key, true);
    }
    function inspect() {
        if (n.demo) {
            const sample = Demo.analysis(entry);
            trackAnalysis.preview(entry.key || "", sample.energy, entry.duration || 0, sample.bpm,
                                  sample.key, qsTr("Synthetic demo analysis"));
        } else {
            trackAnalysis.inspect(entry.key || "", entry.duration || 0);
        }
    }
    function quality(source) {
        const parts = [source.format ? source.format.toUpperCase() : ""];
        if (source.lossless && source.bitDepth)
            parts.push(qsTr("%1 bit").arg(source.bitDepth));
        if (source.lossless && source.sampleRate) {
            const rate = source.sampleRate / 1000;
            parts.push(qsTr("%1 kHz").arg(rate.toLocaleString(Qt.locale(), "f", rate % 1 ? 1 : 0)));
        }
        if (!source.lossless && source.bitRate)
            parts.push(qsTr("%1 kbps").arg(source.bitRate));
        return parts.filter(Boolean).join(" · ");
    }
    function capturePosition() {
        return {offset: contentY};
    }
    function restorePosition(position) {
        contentY = Math.max(0, Math.min(position.offset, contentHeight - height));
    }

    onEntryChanged: {
        inspect();
        credit();
    }
    onWaitedKeyChanged: credit()
    onSubjectChanged: patience.restart()
    onArtistKeysChanged: describeArtists()
    Component.onCompleted: {
        inspect();
        credit();
        describeArtists();
    }
    Timer {
        id: patience
        interval: 4000
        running: true
        onTriggered: page.waitedKey = page.subject
    }
    Component.onDestruction: {
        // A destroyed Binding does not restore the flags, and no other view shows this engine.
        trackAnalysis.detailsEnabled = false;
        trackAnalysis.waveformEnabled = false;
        songCredits.inspect({});
        if (n.demo)
            songCredits.preview([]);
        if (n.demo)
            trackAnalysis.preview("", [], 0, 0, "", "");
        else
            trackAnalysis.inspect("", 0);
    }
    Binding {
        target: trackAnalysis
        property: "detailsEnabled"
        value: page.shown
    }
    Binding {
        target: trackAnalysis
        property: "waveformEnabled"
        value: page.shown
    }

    contentWidth: width
    contentHeight: column.y + column.implicitHeight + T.pageBottom
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ThemeScrollBar {
        colors: page.colors
        topPadding: T.pageTop
    }

    component Fact: Rectangle {
        id: fact
        property string label
        property string value
        Layout.fillWidth: true
        Layout.preferredHeight: T.track + T.pad
        radius: T.radius
        color: T.surface
        border.color: T.line
        border.width: T.border
        Accessible.role: Accessible.StaticText
        Accessible.name: label + ": " + (value || qsTr("unknown"))
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: T.pad
            spacing: 2
            LabelText {
                text: fact.label.toUpperCase()
                color: T.dim
                font.pixelSize: T.small
                font.weight: Font.Bold
                font.letterSpacing: 1.2
            }
            LabelText {
                Layout.fillWidth: true
                text: fact.value || "—"
                color: fact.value ? T.text : T.dim
                elide: Text.ElideRight
                font.pixelSize: T.heading
                font.weight: Font.ExtraBold
            }
        }
    }

    ColumnLayout {
        id: column
        y: T.pageTop
        x: T.margin
        width: page.inner
        spacing: T.pad

        SectionCard {
            framed: page.colors === T
            RowLayout {
                Layout.fillWidth: true
                spacing: T.pad
                Item {
                    objectName: "trackCover"
                    Layout.preferredWidth: Math.min(T.compact ? 150 : 180, page.inner * 0.3)
                    Layout.preferredHeight: Layout.preferredWidth
                    Layout.alignment: Qt.AlignTop
                    MediaContext { entry: page.entry }
                    Cover {
                        width: parent.width
                        art: page.entry.art || ""
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: T.gap
                    LabelText {
                        objectName: "trackTitle"
                        color: page.colors.text
                        Layout.fillWidth: true
                        text: page.entry.title || ""
                        textFormat: Text.PlainText
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                        font.pixelSize: Math.min(T.title, page.inner / 18)
                        font.weight: Font.ExtraBold
                    }
                    MediaCredits {
                        colors: page.colors
                        Layout.fillWidth: true
                        entry: page.entry
                        fontSize: T.body
                    }
                    MediaCredits {
                        colors: page.colors
                        visible: !!page.entry.album?.title
                        Layout.fillWidth: true
                        entry: page.entry
                        showArtists: false
                        showAlbum: true
                        fontSize: T.body
                    }
                    LabelText {
                        objectName: "trackRelease"
                        visible: !!text
                        Layout.fillWidth: true
                        text: [page.released, page.entry.duration ? T.clock(page.entry.duration) : ""]
                            .filter(Boolean).join("  ·  ")
                        color: page.colors.dim
                    }
                    Flow {
                        Layout.fillWidth: true
                        Layout.topMargin: T.gap
                        spacing: T.gap
                        ActionButton {
                            objectName: "trackPlay"
                            primary: true
                            pill: true
                            enabled: n.canPlay && page.entry.playable !== false
                            glyph: page.current && n.playing ? "pause" : "play"
                            text: page.current && n.playing ? qsTr("Pause") : "Lecture"
                            onClicked: page.current ? n.cmd(Source.Toggle) : n.play(page.entry, false, false)
                        }
                        ActionButton {
                            objectName: "trackShare"
                            pill: true
                            visible: !!page.entry.link
                            glyph: "share"
                            hint: qsTr("Copy link")
                            onClicked: n.share(page.entry.link)
                        }
                        ActionButton {
                            objectName: "trackLyrics"
                            pill: true
                            visible: page.current && n.canLyrics
                            glyph: "mic-vocal"
                            active: n.panel && n.lyricsPanel
                            hint: qsTr("Lyrics")
                            onClicked: n.showLyrics()
                        }
                        MediaActions {
                            colors: page.colors
                            entry: page.entry
                            alwaysShowMenu: true
                        }
                    }
                }
            }
        }
        SongCredits {
            objectName: "songCredits"
            artists: page.artists
            taggable: (page.entry.sources || []).some(source => source.local)
        }
        SectionCard {
            objectName: "songArtists"
            visible: page.artists.length > 0
            title: qsTr("Artists")
            GridLayout {
                Layout.fillWidth: true
                Layout.leftMargin: T.gap
                columns: Math.max(1, Math.floor(page.inner / 320))
                columnSpacing: T.pad
                rowSpacing: T.pad
                uniformCellWidths: true
                Repeater {
                    model: page.artists
                    PersonRow {
                        required property var modelData
                        Layout.fillWidth: true
                        name: modelData.title
                        art: modelData.art
                        reference: modelData
                    }
                }
            }
        }
        SectionCard {
            objectName: "songAlbums"
            visible: albums.count > 0
            title: qsTr("Albums")
            ListView {
                id: albums
                readonly property int columns: Math.max(2, Math.floor((width + spacing) / T.cardMinWidth))
                readonly property real side: (width - (columns - 1) * spacing) / columns
                Layout.fillWidth: true
                Layout.preferredHeight: side + T.cardCaptionHeight
                orientation: ListView.Horizontal
                boundsBehavior: Flickable.StopAtBounds
                clip: true
                spacing: T.pad
                model: albumRail
                ScrollBar.horizontal: ThemeScrollBar {}
                delegate: AlbumCard {
                    required property var modelData
                    width: albums.side
                    height: albums.height
                    entry: modelData
                    onClicked: n.open(entry)
                    onPlay: n.play(entry)
                }
            }
        }
        SectionCard {
            visible: page.analyzable
            title: qsTr("Audio analysis")
            RowLayout {
                objectName: "trackFacts"
                visible: page.analyzable && trackAnalysis.status !== Analysis.Unsupported
                Layout.fillWidth: true
                spacing: T.pad
                readonly property bool loading: trackAnalysis.status === Analysis.Loading
                Fact {
                    objectName: "tempoFact"
                    label: qsTr("Tempo")
                    value: parent.loading ? "…" : trackAnalysis.tempo ? qsTr("%1 BPM").arg(trackAnalysis.tempo) : ""
                }
                Fact {
                    objectName: "keyFact"
                    label: qsTr("Key")
                    value: parent.loading ? "…" : trackAnalysis.keyName
                }
                Fact {
                    objectName: "camelotFact"
                    label: qsTr("Camelot")
                    value: parent.loading ? "…" : trackAnalysis.camelot
                }
            }
            MusicalFacts {
                Layout.fillWidth: true
                engine: trackAnalysis
                showSummary: false
            }
            Rectangle {
                objectName: "trackWaveformPanel"
                visible: page.analyzable && trackAnalysis.waveformStatus !== Analysis.Unsupported
                Layout.fillWidth: true
                Layout.preferredHeight: waveColumn.implicitHeight + 2 * T.pad
                radius: T.radius
                color: T.surface
                border.color: T.line
                border.width: T.border
                ColumnLayout {
                    id: waveColumn
                    anchors.fill: parent
                    anchors.margins: T.pad
                    spacing: T.gap
                    readonly property bool ready: trackAnalysis.waveformStatus === Analysis.Ready
                    readonly property bool seekable: page.current && n.canPlay
                        && (n.demo || player.supports(Source.Seeking)) && (page.entry.duration || 0) > 0
                    Scrub {
                        id: seek
                        objectName: "trackWaveform"
                        visible: waveColumn.ready && waveColumn.seekable
                        Layout.fillWidth: true
                        Layout.preferredHeight: T.track + T.pad
                        to: page.entry.duration || 0
                        value: page.position
                        stepSize: 5
                        envelope: visible && trackAnalysis.waveformRevision >= 0
                            ? trackAnalysis.peaks(envelopeSlots) : []
                        Accessible.name: qsTr("Playback position")
                        Accessible.description: qsTr("Loudness waveform from %1").arg(trackAnalysis.waveformSource)
                        onCommit: number => n.cmd(Source.Seek, number)
                    }
                    WaveformBars {
                        id: preview
                        objectName: "trackWaveformPreview"
                        visible: waveColumn.ready && !waveColumn.seekable
                        Layout.fillWidth: true
                        Layout.preferredHeight: T.track + T.pad
                        values: visible && trackAnalysis.waveformRevision >= 0 ? trackAnalysis.peaks(slots) : []
                        progress: page.entry.duration ? page.position / page.entry.duration : 0
                        Accessible.role: Accessible.Graphic
                        Accessible.name: qsTr("Loudness waveform from %1").arg(trackAnalysis.waveformSource)
                    }
                    RowLayout {
                        visible: waveColumn.ready
                        Layout.fillWidth: true
                        LabelText {
                            text: T.clock(seek.pressed ? seek.value : page.position)
                            color: T.dim
                            font.pixelSize: T.small
                        }
                        LabelText {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: waveColumn.seekable ? qsTr("Click the waveform to seek")
                                : n.canPlay ? qsTr("Play the track to seek in its waveform") : ""
                            color: T.dim
                            elide: Text.ElideRight
                            font.pixelSize: T.small
                        }
                        LabelText {
                            text: T.clock(page.entry.duration)
                            color: T.dim
                            font.pixelSize: T.small
                        }
                    }
                    LabelText {
                        objectName: "waveformNote"
                        visible: !!text
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        color: T.dim
                        font.pixelSize: T.small
                        text: {
                            switch (trackAnalysis.waveformStatus) {
                            case Analysis.Loading:
                                return qsTr("Loading the waveform…");
                            case Analysis.Unavailable:
                                return qsTr("No waveform from the source for this track.");
                            case Analysis.Failed:
                                return qsTr("The waveform could not be loaded.");
                            default:
                                return "";
                            }
                        }
                    }
                }
            }
        }
        SectionCard {
            visible: sources.count > 0
            title: qsTr("Sources")
            Repeater {
                id: sources
                model: page.entry.sources || []
                delegate: RowLayout {
                    objectName: "trackSource"
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true
                    Layout.preferredHeight: T.row
                    spacing: T.pad
                    opacity: modelData.available ? 1 : T.muted
                    Accessible.role: Accessible.StaticText
                    Accessible.name: [modelData.provider, page.quality(modelData),
                                      modelData.available ? "" : qsTr("Unavailable")].filter(Boolean).join(", ")
                    LabelText {
                        text: modelData.provider
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                        Layout.maximumWidth: page.inner * 0.4
                    }
                    LabelText {
                        objectName: "sourceQuality"
                        Layout.fillWidth: true
                        text: page.quality(modelData)
                        color: T.dim
                        elide: Text.ElideRight
                    }
                    LabelText {
                        visible: !modelData.available
                        text: qsTr("Unavailable")
                        color: T.dim
                        font.pixelSize: T.small
                    }
                }
            }
        }
    }
}
