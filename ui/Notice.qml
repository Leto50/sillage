import QtQuick

// A short message in the middle of the top of the page, such as what became of an edit. It leaves by
// itself. It is not a popup, which would keep clicks from the page.
Item {
    id: notice
    objectName: "notice"
    // What it lies on, and how much of its width shows.
    required property Item page
    required property real breadth
    // What the buttons at the top of the page leave free of their row, and the first free line below.
    required property rect row
    required property real below
    // A single line stands between the buttons, unless it would touch one.
    readonly property bool beside: words.lineCount < 2
        && width / 2 + T.gap <= Math.min(breadth / 2 - row.left, row.right - breadth / 2)
    property bool told: false

    function tell(message) {
        words.text = message;
        told = true;
        patience.restart();
    }

    x: Math.round(page.x + (breadth - width) / 2)
    y: Math.round(page.y + (beside ? row.y + (row.height - height) / 2 : below))
    width: Math.min(Math.ceil(words.implicitWidth), breadth - 4 * T.pad) + 2 * T.pad
    height: words.height + 2 * T.gap
    visible: opacity > 0
    opacity: told ? 1 : 0
    Behavior on opacity {
        enabled: T.fast > 0
        NumberAnimation { duration: T.fast }
    }
    PopupGlass {
        anchors.fill: parent
        source: notice.page
        radius: T.radius
        rise: 0.3
    }
    LabelText {
        id: words
        objectName: "noticeText"
        x: T.pad
        y: T.gap
        width: notice.width - 2 * T.pad
        wrapMode: Text.Wrap
        elide: Text.ElideNone
        horizontalAlignment: Text.AlignHCenter
    }
    Timer {
        id: patience
        objectName: "noticePatience"
        interval: 4600
        onTriggered: notice.told = false
    }
}
