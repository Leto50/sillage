import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Flickable {
    clip: true
    contentHeight: form.height + T.pageBottom + T.margin + form.y
    ScrollBar.vertical: ThemeScrollBar {}
    ColumnLayout {
        id: form
        x: T.margin
        y: T.pageTop
        width: Math.min(parent.width - x * 2, 720)
        spacing: T.pad
        LabelText {
            text: sourceSession.connected || n.demo ? "Réglages" : "Bienvenue dans Sillage"
            font.pixelSize: T.title
            font.bold: true
            Layout.fillWidth: true
        }
        LabelText {
            visible: n.demo
            text: "Démonstration sans audio · relancez Sillage sans --demo pour vous connecter."
            color: T.accent
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        Loader {
            Layout.fillWidth: true
            source: systemApp.settingsPage
            visible: status === Loader.Ready
        }
        ActionButton {
            visible: n.canOutput
            glyph: "speaker"
            text: player.state.device || "Choisir un lecteur"
            onClicked: n.showPanel(true)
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
                    border.width: T.prefs.accent === modelData ? T.border + 2 : 0
                    TapHandler {
                        onTapped: T.prefs.accent = modelData
                    }
                }
            }
            ActionButton {
                text: qsTr("Accent du thème")
                active: !T.prefs.accent
                onClicked: T.prefs.accent = ""
            }
        }
        Flow {
            Layout.fillWidth: true
            spacing: T.gap
            ActionButton {
                text: qsTr("Recharger le thème")
                glyph: "refresh-cw"
                onClicked: systemApp.reload()
            }
            ActionButton {
                text: qsTr("Visibilité selon le thème")
                glyph: "panel-left"
                active: T.sidebarPreference === "theme"
                onClicked: T.setSidebar("theme")
            }
        }
        LabelText {
            objectName: "themeDiagnostics"
            Layout.fillWidth: true
            visible: systemApp.themeDiagnostics.length > 0
            text: systemApp.themePath + "\n" + systemApp.themeDiagnostics.join("\n")
            textFormat: Text.PlainText
            wrapMode: Text.WrapAnywhere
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
