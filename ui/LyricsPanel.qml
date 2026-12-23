import Sillage 1.0
import QtQuick
import QtQuick.Layouts

// Lyrics in the right panel, with their source and their timing below them. Loading and timing come
// from the shared `lyrics` engine.
Item {
    id: panel
    objectName: "lyricsPanel"
    // From the edge of the panel to the text.
    required property int inset
    property bool floating: false
    readonly property int step: 250

    function message() {
        switch (lyrics.status) {
        case Lyrics.Loading:
            return qsTr("Loading lyrics…");
        case Lyrics.Unsupported:
            return qsTr("This source does not provide lyrics.");
        case Lyrics.Unavailable:
            return qsTr("No lyrics are available for this track.");
        case Lyrics.Failed:
            return qsTr("Lyrics could not be loaded.");
        default:
            return "";
        }
    }
    function offsetText() {
        const seconds = (Math.abs(lyrics.offset) / 1000).toFixed(2);
        return lyrics.offset === 0 ? qsTr("On time")
            : lyrics.offset > 0 ? qsTr("%1 s later").arg(seconds) : qsTr("%1 s earlier").arg(seconds);
    }

    PanelRest {
        objectName: "lyricsState"
        anchors.fill: parent
        anchors.leftMargin: panel.inset
        anchors.rightMargin: panel.inset
        visible: !list.readable
        small: panel.floating
        glyph: n.now.title ? "mic-vocal" : ""
        title: n.now.title ? "" : qsTr("Nothing is playing")
        text: n.now.title ? panel.message() : qsTr("Lyrics will appear here.")
        PaneButton {
            objectName: "lyricsRetry"
            visible: lyrics.status === Lyrics.Failed || lyrics.status === Lyrics.Unavailable
            text: qsTr("Try again")
            onClicked: lyrics.retry()
        }
    }
    LyricsList {
        id: list
        objectName: "lyricsList"
        // The sung line may enter the margin on its right.
        indent: 10
        anchors.fill: parent
        anchors.leftMargin: panel.inset - indent
        anchors.rightMargin: 10
        anchors.bottomMargin: foot.height
    }
    PaneButton {
        objectName: "lyricsFollow"
        visible: list.away
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: list.bottom
        anchors.bottomMargin: T.gap
        glyph: "locate-fixed"
        text: qsTr("Back to current line")
        onClicked: list.resume()
    }
    Column {
        id: foot
        visible: list.readable
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: panel.inset
        anchors.rightMargin: panel.inset - 6
        topPadding: panel.floating ? 0 : 4
        bottomPadding: panel.floating ? 4 : T.gap + 4
        LabelText {
            width: parent.width - 6
            visible: !!text
            text: list.notice
            wrapMode: Text.Wrap
            color: T.dim
            font.pixelSize: T.small
        }
        RowLayout {
            width: parent.width
            height: 28
            spacing: 0
            LabelText {
                id: origin
                Layout.fillWidth: true
                text: !lyrics.source ? "" : lyrics.language
                    ? qsTr("Source: %1 · %2").arg(lyrics.source).arg(lyrics.language)
                    : qsTr("Source: %1").arg(lyrics.source)
                textFormat: Text.PlainText
                color: T.dim
                font.pixelSize: T.small
            }
            // Between the two buttons that move the lines, how far they already are.
            component Nudge: ActionButton {
                implicitWidth: 28
                implicitHeight: 28
                size: 14
                tint: hovered || visualFocus ? T.text : T.dim
            }
            Nudge {
                objectName: "lyricsResetTiming"
                visible: list.synced && lyrics.offset !== 0
                glyph: "rotate-ccw"
                hint: qsTr("Reset lyrics timing")
                onClicked: lyrics.offset = 0
            }
            Nudge {
                objectName: "lyricsEarlier"
                visible: timing.visible
                glyph: "minus"
                hint: qsTr("Show lyrics earlier")
                enabled: lyrics.offset > -10000
                onClicked: lyrics.offset -= panel.step
            }
            LabelText {
                id: timing
                objectName: "lyricsTiming"
                visible: list.synced && !n.demo
                text: panel.offsetText()
                color: lyrics.offset === 0 ? T.dim : T.text
                font.pixelSize: T.small
            }
            Nudge {
                objectName: "lyricsLater"
                visible: timing.visible
                glyph: "plus"
                hint: qsTr("Show lyrics later")
                enabled: lyrics.offset < 10000
                onClicked: lyrics.offset += panel.step
            }
        }
    }
}
