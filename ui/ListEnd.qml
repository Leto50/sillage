import QtQuick

// The end of a list: more is coming, it did not come, or there is nothing at all.
Item {
    id: end
    property QtObject colors: T
    property bool filled: false
    property string nothing: ""
    implicitHeight: Math.max(words.implicitHeight, retry.visible ? retry.implicitHeight : 0)
    LabelText {
        id: words
        anchors.verticalCenter: parent.verticalCenter
        visible: !retry.visible
        text: n.loading ? "Chargement…" : end.filled ? "" : end.nothing
        color: end.colors.dim
    }
    Retry {
        id: retry
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width
        visible: n.failed && !n.loading
        colors: end.colors
        onClicked: n.retry()
    }
}
