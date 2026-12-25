import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Asks before the token goes to a server whose certificate no known authority signed.
GlassDialog {
    id: prompt
    property var details: ({})
    breadth: 544
    closePolicy: Popup.NoAutoClose
    title: details.changed ? "Le certificat a changé" : "Faire confiance à ce certificat ?"
    lead: "Son autorité de certification est inconnue. Comparez l’empreinte avec celle de votre serveur avant d’envoyer votre jeton."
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
    GridLayout {
        Layout.fillWidth: true
        Layout.topMargin: 18
        columns: 2
        columnSpacing: 20
        rowSpacing: 7
        component Name: LabelText {
            Layout.alignment: Qt.AlignTop
            color: T.dim
        }
        component Value: LabelText {
            Layout.fillWidth: true
            textFormat: Text.PlainText
            wrapMode: Text.WrapAnywhere
        }
        Name { text: "Adresse" }
        Value { text: prompt.details.origin || "" }
        Name { text: "Émetteur" }
        Value { text: prompt.details.issuer || "Inconnu" }
        Name { text: "Expire le" }
        Value { text: prompt.details.expires || "" }
    }
    TextEdit {
        id: fingerprint
        // Two lines of sixteen bytes, which are easier to compare than a line cut anywhere.
        readonly property real line: digits.advanceWidth("00:") * 16 + 1
        Layout.fillWidth: true
        Layout.topMargin: 8
        padding: 13
        rightPadding: Math.max(padding, width - leftPadding - line)
        readOnly: true
        selectByMouse: true
        textFormat: TextEdit.PlainText
        wrapMode: TextEdit.WrapAnywhere
        font.family: "monospace"
        font.pixelSize: 13
        color: T.text
        selectionColor: T.accent
        selectedTextColor: T.ink
        text: prompt.details.fingerprint || ""
        Accessible.name: "Empreinte SHA-256"
        FontMetrics {
            id: digits
            font: fingerprint.font
        }
        Rectangle {
            z: -1
            anchors.fill: parent
            radius: T.radius
            color: T.well
        }
    }
    answers: [
        PaneButton {
            id: refuse
            bare: true
            text: "Refuser"
            onClicked: prompt.decide(false, false)
        },
        PaneButton {
            text: "Pour cette session"
            onClicked: prompt.decide(true, false)
        },
        ActionButton {
            pill: true
            primary: true
            text: "Toujours faire confiance"
            onClicked: prompt.decide(true, true)
        }
    ]
}
