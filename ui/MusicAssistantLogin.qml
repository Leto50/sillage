import QtQuick

// The address of a Music Assistant server and a token of its user. The welcome page shows it alone,
// and the settings show it to change the connection.
Column {
    id: form
    property QtObject colors: parent?.colors ?? T
    property bool welcome: true
    // Whether the connection can stay as it is.
    property bool optional: false
    // The form is no longer needed.
    signal done
    spacing: 11

    function submit() {
        // A refused address keeps the token, which is long to find again.
        if (sourceSession.login(server.text, token.text, keep.on)) {
            token.clear();
            done();
        }
    }
    LabelText {
        visible: form.welcome
        width: parent.width
        bottomPadding: 11
        text: qsTr("Connect your library with the address of the server and a token created in your Music Assistant profile.")
        wrapMode: Text.Wrap
        lineHeight: 1.1
        color: form.colors.dim
    }
    Field {
        id: server
        colors: form.colors
        objectName: "serverAddress"
        width: parent.width
        text: sourceSession.address
        placeholderText: "http://musicassistant.local:8095"
        Accessible.name: qsTr("Server address")
        onAccepted: token.forceActiveFocus()
    }
    Field {
        id: token
        colors: form.colors
        objectName: "serverToken"
        width: parent.width
        placeholderText: qsTr("Personal access token")
        echoMode: TextInput.Password
        Accessible.name: placeholderText
        onAccepted: form.submit()
    }
    SettingLine {
        width: parent.width
        text: qsTr("Remember in the keyring")
        Toggle {
            id: keep
            objectName: "keepToken"
            label: qsTr("Remember in the keyring")
            on: true
            onClicked: on = !on
        }
    }
    Row {
        spacing: 10
        ActionButton {
            objectName: "connect"
            width: form.welcome ? form.width : implicitWidth
            height: form.welcome ? 43 : T.row
            pill: true
            primary: true
            text: qsTr("Connect")
            font.pixelSize: form.welcome ? 15 : T.body
            onClicked: form.submit()
        }
        PaneButton {
            objectName: "cancelConnection"
            colors: form.colors
            visible: form.optional
            bare: true
            text: qsTr("Cancel")
            onClicked: form.done()
        }
    }
    // The page is centred, so this line keeps its place while it is empty.
    LabelText {
        objectName: "connectionStatus"
        visible: form.welcome
        width: parent.width
        topPadding: 3
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        color: form.colors.dim
        font.pixelSize: 13
        text: sourceSession.configured ? sourceSession.status : " "
    }
    LabelText {
        objectName: "clearTextWarning"
        visible: form.welcome || opacity > 0
        opacity: server.text.trim().startsWith("http://") ? 1 : 0
        width: parent.width
        horizontalAlignment: form.welcome ? Text.AlignHCenter : Text.AlignLeft
        wrapMode: Text.Wrap
        color: form.colors.dim
        font.pixelSize: 13
        text: qsTr("HTTP sends the token in clear text. Use HTTPS or a local network that you trust.")
    }
}
