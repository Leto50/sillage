import Sillage 1.0
import QtQuick
import QtQuick.Controls

// The cover of a page, as large as the window allows. It grows from its place on the page, and goes
// back there after a click anywhere or Escape.
Popup {
    // Not `zoom`, which a cover has too.
    id: large
    objectName: "coverZoom"
    // The cover on the page, which leaves its place to the large one.
    property Item origin: null
    property string art: ""
    property bool round: false
    // The keyboard opened it.
    property bool keyed: false
    // From the page, at 0, to the middle of the window.
    property real progress: 0
    property rect start
    // The number of pixels to load. A window that changes its size does not load it again.
    property int detail: 0
    readonly property int side: Math.round(Math.min(width, height) * 0.86)
    // Without full motion it fades in where it is.
    readonly property bool grows: T.slow > 0
    readonly property bool away: visible && grows

    function show(cover, picture, circle) {
        origin = cover;
        art = picture;
        round = circle;
        keyed = cover.visualFocus;
        detail = Math.min(1536, Math.ceil(side * T.screenScale / 256) * 256);
        measure();
        open();
    }
    function measure() {
        if (origin)
            start = origin.mapToItem(null, Qt.rect(0, 0, origin.width, origin.height));
    }
    function blend(from, to) {
        return from + (to - from) * progress;
    }

    parent: Overlay.overlay
    width: parent?.width ?? 0
    height: parent?.height ?? 0
    padding: 0
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape
    // The background blurs the window, and dims it.
    Overlay.modal: Item {}
    background: Item {
        id: behind
        readonly property bool frosted: backdrop.able && T.theme.blur
        opacity: large.progress
        Frost {
            id: backdrop
            source: behind.frosted && large.visible ? win.contentItem : null
            area: Qt.rect(0, 0, behind.width, behind.height)
            reach: 12
            shrink: 9
        }
        Rectangle {
            anchors.fill: parent
            visible: behind.frosted
            color: win.color
            ShaderEffect {
                anchors.fill: parent
                property var source: backdrop.picture
            }
        }
        Rectangle {
            anchors.fill: parent
            color: "black"
            opacity: !behind.frosted ? 0.8 : T.dusk ? 0.62 : 0.2
        }
    }
    onOpened: progress = 1
    onAboutToHide: measure()
    onClosed: {
        progress = 0;
        if (!keyed) {
            clicks.settle();
        } else if (origin?.visible) {
            origin.forceActiveFocus();
            // Qt may have given the focus back already, without its outline.
            origin.focusReason = Qt.TabFocusReason;
        }
        origin = null;
    }
    component Travel: Transition {
        id: travel
        property bool opening: true
        enabled: T.fast > 0
        NumberAnimation {
            target: large
            property: "progress"
            to: travel.opening ? 1 : 0
            duration: large.grows ? T.slow * 1.4 : T.fast
            easing.type: T.curve
        }
    }
    enter: Travel {}
    exit: Travel { opening: false }
    contentItem: MouseArea {
        focus: true
        acceptedButtons: Qt.AllButtons
        cursorShape: Qt.PointingHandCursor
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Close the picture")
        Accessible.onPressAction: large.close()
        onClicked: {
            large.keyed = false;
            large.close();
        }
        // A key that stays down counts once. It may be the one that opened the picture.
        Keys.onReturnPressed: event => leave(event)
        Keys.onEnterPressed: event => leave(event)
        Keys.onSpacePressed: event => {
            if (!event.isAutoRepeat && n.canPlay)
                n.cmd(Source.Toggle);
        }
        function leave(event) {
            if (!event.isAutoRepeat)
                large.close();
        }
        // The keys of the window do not reach it.
        PlayerKeys {
            free: large.visible
            typing: false
        }
        Loader {
            id: frame
            // Its size stays the same while it grows, so that nothing is drawn again.
            readonly property real shrink: large.start.width / Math.max(1, width)
            active: large.visible
            width: large.side
            height: width
            x: Math.round((parent.width - width) / 2)
            y: Math.round((parent.height - height) / 2)
            opacity: large.grows ? 1 : large.progress
            transform: [
                Scale {
                    xScale: large.grows ? large.blend(frame.shrink, 1) : 1
                    yScale: xScale
                },
                Translate {
                    x: large.grows ? large.blend(large.start.x - frame.x, 0) : 0
                    y: large.grows ? large.blend(large.start.y - frame.y, 0) : 0
                }
            ]
            sourceComponent: Item {
                component Picture: Cover {
                    width: frame.width
                    round: large.round
                    // The corners start like those of the page.
                    corner: large.grows ? large.blend(T.cardRadius / Math.max(0.01, frame.shrink), T.cardRadius) : T.cardRadius
                    radiant: true
                    outline: Qt.alpha("#ffffff", 0.17)
                }
                // The page has it already, so it is there at once.
                Picture {
                    objectName: "zoomedCover"
                    art: large.art
                    pixels: 512
                }
                Picture {
                    objectName: "zoomedDetail"
                    visible: picture.status === Image.Ready
                    color: "transparent"
                    art: large.detail > 512 ? player.artwork(large.art, large.detail) : ""
                    pixels: large.detail
                }
            }
        }
    }
}
