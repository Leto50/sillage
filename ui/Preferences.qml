import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Flickable {
    clip: true
    contentHeight: form.height + T.dock + 2 * T.margin + form.y
    ScrollBar.vertical: ScrollBar {}
    ColumnLayout {
        id: form
        x: T.margin
        y: T.track + T.pad
        width: Math.min(parent.width - x * 2, 720)
        spacing: T.pad
        LabelText {
            text: systemApp.address || n.demo ? "Réglages" : "Bienvenue dans Sillage"
            font.pixelSize: T.title
            font.bold: true
            Layout.fillWidth: true
        }
        LabelText {
            visible: !systemApp.address && !n.demo
            text: "Connectez votre bibliothèque avec l’adresse du serveur et un jeton créé dans votre profil Music Assistant."
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        LabelText {
            visible: n.demo
            text: "Démonstration sans audio · relancez Sillage sans --demo pour vous connecter."
            color: T.accent
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        LabelText {
            text: "Music Assistant"
            font.pixelSize: T.heading
            font.bold: true
        }
        Field {
            id: server
            Layout.fillWidth: true
            text: systemApp.address
            placeholderText: "http://musicassistant.local:8095"
            enabled: !n.demo
        }
        Field {
            id: password
            Layout.fillWidth: true
            placeholderText: "Jeton d’accès personnel"
            echoMode: TextInput.Password
            enabled: !n.demo
            onAccepted: connectButton.clicked()
        }
        LabelText {
            visible: server.text.startsWith("http://")
            text: "HTTP transmet le jeton en clair. Utilisez HTTPS ou un réseau local de confiance."
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        Flow {
            Layout.fillWidth: true
            spacing: T.gap
            ActionButton {
                id: connectButton
                pill: true
                primary: true
                text: "Se connecter"
                enabled: !n.demo
                onClicked: {
                    systemApp.login(server.text, password.text, remember.active);
                    password.clear();
                }
            }
            ActionButton {
                id: remember
                active: true
                glyph: active ? "check" : "plus"
                text: "Mémoriser dans le trousseau"
                onClicked: active = !active
            }
            ActionButton {
                text: "Oublier"
                visible: !!systemApp.address && !n.demo
                onClicked: {
                    systemApp.logout();
                    server.clear();
                }
            }
        }
        LabelText {
            text: systemApp.status
            color: T.dim
            Layout.fillWidth: true
        }
        ActionButton {
            visible: systemApp.trusted && !n.demo
            text: "Retirer la confiance et déconnecter"
            onClicked: systemApp.forgetCertificate()
        }
        LabelText {
            text: "Sortie audio"
            font.pixelSize: T.heading
            font.bold: true
        }
        RowLayout {
            Field {
                id: spin
                Layout.fillWidth: true
                placeholderText: "ws://serveur:8927/sendspin"
                text: systemApp.audioUrl
            }
            ActionButton {
                pill: true
                enabled: !n.demo && systemApp.connected
                text: systemApp.local ? "Arrêter Sendspin" : "Écouter sur ce PC"
                onClicked: systemApp.toggleLocal(spin.text)
            }
        }
        ActionButton {
            glyph: "speaker"
            text: player.state.device || "Choisir un lecteur"
            onClicked: n.showPanel(true)
        }
        LabelText {
            visible: systemApp.local
            text: player.state.local ? "Ce PC est la sortie active." : player.state.waiting ? "Connexion du lecteur local à Music Assistant…" : "Lecteur introuvable. Vérifiez le port Sendspin puis relancez-le."
            color: T.dim
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        LabelText {
            text: "Apparence"
            font.pixelSize: T.heading
            font.bold: true
        }
        Flow {
            Layout.fillWidth: true
            spacing: T.gap
            Repeater {
                model: T.swatches
                Rectangle {
                    required property string modelData
                    width: T.row
                    height: width
                    radius: width
                    color: modelData
                    border.color: T.text
                    border.width: T.accent == color ? 3 : 0
                    TapHandler {
                        onTapped: T.prefs.accent = modelData
                    }
                }
            }
            ActionButton {
                text: "Recharger le thème"
                glyph: "refresh-cw"
                onClicked: {
                    T.prefs.accent = "";
                    systemApp.reload();
                }
            }
        }
        RowLayout {
            ActionButton {
                glyph: active ? "check" : "plus"
                text: "Animations"
                active: T.prefs.animations
                onClicked: T.prefs.animations = !active
            }
            ActionButton {
                glyph: active ? "check" : "plus"
                text: "Vue compacte"
                active: T.prefs.compact
                onClicked: T.prefs.compact = !active
            }
        }
    }
}
