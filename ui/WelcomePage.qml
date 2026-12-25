import QtQuick
import QtQuick.Controls

// What the window shows before it knows any source: the login form of the source, and nothing else.
Flickable {
    id: page
    objectName: "welcomePage"
    clip: true
    contentWidth: width
    contentHeight: Math.max(height, form.height + T.pageTop + T.margin)
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ThemeScrollBar {
        topPadding: T.pageTop
    }
    FocusReveal {
        view: page
    }
    Column {
        id: form
        anchors.horizontalCenter: parent.horizontalCenter
        // In the middle of the page, but never under the toolbar.
        y: Math.max(T.pageTop, Math.round((page.contentHeight - height) / 2))
        width: Math.min(396, page.width - 2 * T.margin)
        Image {
            source: "../assets/icon.svg"
            sourceSize: Qt.size(64, 64)
        }
        PageTitle {
            width: parent.width
            topPadding: 20
            bottomPadding: 9
            text: qsTr("Welcome to Sillage")
            font.pixelSize: 34
        }
        Loader {
            objectName: "loginForm"
            width: parent.width
            source: systemApp.loginPage
        }
    }
}
