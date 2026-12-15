import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: prompt
    property var details: ({})
    anchors.centerIn: Overlay.overlay
    width: Math.min(Overlay.overlay.width - T.margin, 610)
    modal: true
    focus: true
    closePolicy: Popup.NoAutoClose
    padding: T.pad * 1.5
    Overlay.modal: Rectangle {
        color: T.topShade
    }
    background: Rectangle {
        color: T.surface
        radius: T.radius * 1.5
        border.color: T.line
        border.width: T.border
    }
    Shortcut {
        sequence: "Escape"
        enabled: prompt.visible
        onActivated: prompt.decide(false, false)
    }
    function decide(allow, persist) {
        close();
        sourceSession.decideCertificate(allow, persist);
    }
    Connections {
        target: sourceSession
        function onCertificateRequested(info) {
            prompt.details = info;
            prompt.open();
            refuse.forceActiveFocus();
        }
    }
    contentItem: ColumnLayout {
        spacing: T.gap
        LabelText {
            Layout.fillWidth: true
            font.pixelSize: T.heading
            font.bold: true
            text: prompt.details.changed ? "Le certificat a changé" : "Faire confiance à ce certificat ?"
        }
        LabelText {
            Layout.fillWidth: true
            textFormat: Text.PlainText
            text: prompt.details.origin || ""
            color: T.accent
            font.bold: true
            wrapMode: Text.WrapAnywhere
        }
        LabelText {
            Layout.fillWidth: true
            text: "L’autorité de certification est inconnue. Comparez l’empreinte avec celle de votre serveur avant d’envoyer votre jeton."
            wrapMode: Text.WordWrap
        }
        LabelText {
            Layout.fillWidth: true
            textFormat: Text.PlainText
            text: "Émetteur · " + (prompt.details.issuer || "Inconnu")
        }
        LabelText {
            text: "Valable jusqu’au " + (prompt.details.expires || "")
        }
        LabelText {
            Layout.topMargin: T.gap
            text: "Empreinte SHA-256"
            font.bold: true
        }
        TextEdit {
            Layout.fillWidth: true
            readOnly: true
            selectByMouse: true
            textFormat: TextEdit.PlainText
            wrapMode: TextEdit.WrapAnywhere
            font.family: "monospace"
            font.pixelSize: T.body
            color: T.text
            text: prompt.details.fingerprint || ""
        }
        LabelText {
            Layout.fillWidth: true
            text: "La décision vaut uniquement pour cette adresse et ce certificat. Après son renouvellement, Sillage redemandera votre accord."
            color: T.dim
            wrapMode: Text.WordWrap
            font.pixelSize: T.small
        }
        Flow {
            Layout.fillWidth: true
            Layout.topMargin: T.gap
            spacing: T.gap
            ActionButton {
                id: refuse
                pill: true
                text: "Refuser"
                onClicked: prompt.decide(false, false)
            }
            ActionButton {
                pill: true
                text: "Pour cette session"
                onClicked: prompt.decide(true, false)
            }
            ActionButton {
                pill: true
                text: "Faire confiance et mémoriser"
                onClicked: prompt.decide(true, true)
            }
        }
    }
}
