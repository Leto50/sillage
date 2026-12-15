import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    spacing: T.pad
    LabelText {
        visible: !sourceSession.address && !n.demo
        text: "Connectez votre bibliothèque avec l’adresse du serveur et un jeton créé dans votre profil Music Assistant."
        Layout.fillWidth: true
        wrapMode: Text.Wrap
    }
    LabelText {
        text: systemApp.sourceName
        font.pixelSize: T.heading
        font.bold: true
    }
    Field {
        id: server
        Layout.fillWidth: true
        text: sourceSession.address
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
                sourceSession.login(server.text, password.text, remember.active);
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
            visible: !!sourceSession.address && !n.demo
            onClicked: {
                sourceSession.logout();
                server.clear();
            }
        }
    }
    LabelText {
        text: sourceSession.status
        color: T.dim
        Layout.fillWidth: true
    }
    ActionButton {
        visible: sourceSession.trusted && !n.demo
        text: "Retirer la confiance et déconnecter"
        onClicked: sourceSession.forgetCertificate()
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
            placeholderText: "ws://serveur:8927/sendspin ou wss://proxy/sendspin"
            text: sourceSession.audioUrl
        }
        ActionButton {
            pill: true
            enabled: !n.demo && (sourceSession.connected || sourceSession.local)
            text: sourceSession.local ? "Arrêter Sendspin" : "Écouter sur ce PC"
            onClicked: sourceSession.toggleLocal(spin.text)
        }
    }
    LabelText {
        visible: sourceSession.local
        text: {
            if (sourceSession.pairingCode)
                return "Code à saisir dans Music Assistant · " + sourceSession.pairingCode;
            if (sourceSession.pairing)
                return "Dans Music Assistant, ouvrez les réglages du lecteur Sillage et lancez l’appairage. Le code apparaîtra ici.";
            if (player.state.local)
                return "Ce PC est la sortie active.";
            return player.state.waiting ? "Connexion du lecteur local à Music Assistant…" : "Vérifiez le port Sendspin et retirez Sillage de tout groupe, puis relancez le lecteur.";
        }
        color: T.dim
        Layout.fillWidth: true
        wrapMode: Text.Wrap
    }
}
