import QtQuick

// The connection to Music Assistant, and this computer as one of its players.
SettingsTab {
    id: page
    property bool editing: false
    readonly property bool asked: editing || sourceSession.stuck

    SettingRow {
        name: "Music Assistant"
        note: qsTr("Your library and your players.")
        Row {
            width: parent.width
            spacing: 14
            Rectangle {
                id: tile
                width: 46
                height: width
                radius: 13
                color: page.colors.lit
                border.width: T.border
                border.color: page.colors.hair
                Glyph {
                    anchors.centerIn: parent
                    glyph: "server"
                    color: page.colors.text
                    size: 22
                }
            }
            Column {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - tile.width - parent.spacing
                LabelText {
                    objectName: "sourceStatus"
                    width: parent.width
                    text: sourceSession.connected ? qsTr("Connected") : sourceSession.status
                    color: page.colors.text
                    wrapMode: Text.Wrap
                    font.pixelSize: 16
                    font.weight: T.semibold
                }
                LabelText {
                    width: parent.width
                    text: sourceSession.address
                    textFormat: Text.PlainText
                    color: page.colors.dim
                    font.pixelSize: 13
                }
            }
        }
        Item {
            width: 1
            height: page.asked ? 20 : 18
        }
        Loader {
            readonly property QtObject colors: page.colors
            active: page.asked
            visible: active
            width: Math.min(parent.width, 560)
            sourceComponent: MusicAssistantLogin {
                welcome: false
                optional: !sourceSession.stuck
                onDone: page.editing = false
            }
        }
        Flow {
            // Editing a connection that works needs the form alone.
            visible: !page.asked || sourceSession.stuck
            width: parent.width
            topPadding: page.asked ? 18 : 0
            spacing: 26
            TextAction {
                colors: page.colors
                objectName: "editConnection"
                visible: !page.asked
                glyph: "pencil"
                text: qsTr("Edit the connection")
                onClicked: page.editing = true
            }
            TextAction {
                colors: page.colors
                objectName: "forgetServer"
                glyph: "log-out"
                text: qsTr("Forget this server")
                onClicked: sourceSession.logout()
            }
        }
    }
    SettingRow {
        visible: sourceSession.trusted
        name: qsTr("Certificate")
        note: qsTr("Its authority is unknown, and you accepted it.")
        TextAction {
            colors: page.colors
            objectName: "forgetCertificate"
            glyph: "shield-check"
            text: qsTr("Stop trusting it and disconnect")
            onClicked: sourceSession.forgetCertificate()
        }
    }
    SettingRow {
        name: qsTr("Listening")
        note: qsTr("This computer becomes a player of Music Assistant.")
        SettingLine {
            text: qsTr("Listen on this computer")
            note: !sourceSession.local || sourceSession.pairing ? ""
                : player.state.local ? qsTr("This computer is the active output.")
                : player.state.waiting ? qsTr("The player is connecting to Music Assistant…")
                : qsTr("Check the Sendspin port and take Sillage out of any group, then switch this off and on.")
            Toggle {
                objectName: "listenHere"
                label: qsTr("Listen on this computer")
                enabled: sourceSession.connected || sourceSession.local
                on: sourceSession.local
                onClicked: sourceSession.toggleLocal(endpoint.text)
            }
        }
        SettingLine {
            id: address
            text: qsTr("Sendspin address")
            Field {
                id: endpoint
                colors: page.colors
                objectName: "sendspinAddress"
                width: Math.min(322, address.width * 0.6)
                font.pixelSize: 13
                placeholderText: "ws://server:8927/sendspin"
                // The player reads it when it starts.
                readOnly: sourceSession.local
                text: sourceSession.audioUrl
                Accessible.name: qsTr("Sendspin address")
                Connections {
                    target: sourceSession
                    function onChanged() {
                        if (!endpoint.activeFocus)
                            endpoint.text = sourceSession.audioUrl;
                    }
                }
            }
        }
    }
    SettingRow {
        visible: sourceSession.pairing
        name: qsTr("Pairing")
        note: qsTr("In Music Assistant, open the settings of the Sillage player, start pairing and type this code.")
        LabelText {
            objectName: "pairingCode"
            readonly property string code: sourceSession.pairingCode
            text: code.length === 6 ? code.slice(0, 3) + " " + code.slice(3) : code || qsTr("Waiting for the code…")
            color: code ? page.colors.text : page.colors.dim
            font.pixelSize: code ? 30 : T.body
            font.weight: code ? T.semibold : Font.Normal
            font.letterSpacing: code ? 1.5 : 0
        }
    }
}
