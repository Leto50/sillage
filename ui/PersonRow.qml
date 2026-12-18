import QtQuick
import QtQuick.Layouts

// Someone behind a song, with a portrait or a monogram and the roles they held.
RowLayout {
    id: person
    required property string name
    property string art: ""
    property var roles: []
    // The source's artist, when this person has a page there.
    property var reference: null
    readonly property bool linked: n.canBrowse && !!reference?.key
    spacing: T.pad
    Accessible.role: Accessible.StaticText
    Accessible.name: [name, roles.join(", ")].filter(Boolean).join(": ")

    Rectangle {
        Layout.preferredWidth: T.track * 0.75
        Layout.preferredHeight: width
        Layout.alignment: Qt.AlignTop
        radius: width / 2
        color: T.hover
        border.color: T.line
        border.width: T.border
        LabelText {
            anchors.centerIn: parent
            visible: !person.art
            text: person.name.split(/\s+/).map(word => Array.from(word)[0] || "").slice(0, 2).join("").toUpperCase()
            textFormat: Text.PlainText
            color: T.dim
            font.weight: Font.Bold
        }
        Cover {
            visible: !!person.art
            width: parent.width
            round: true
            art: person.art
        }
        TapHandler {
            enabled: person.linked
            onTapped: n.open(person.reference)
        }
        HoverHandler {
            enabled: person.linked
            cursorShape: Qt.PointingHandCursor
        }
    }
    ColumnLayout {
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignVCenter
        spacing: T.gap / 2
        MediaLink {
            visible: person.linked
            objectName: "personLink"
            Layout.fillWidth: true
            Layout.maximumWidth: implicitWidth
            text: person.name
            tint: T.text
            font.pixelSize: T.body
            onClicked: n.open(person.reference)
        }
        LabelText {
            objectName: "personName"
            visible: !person.linked
            Layout.fillWidth: true
            text: person.name
            textFormat: Text.PlainText
            elide: Text.ElideRight
        }
        Flow {
            visible: person.roles.length > 0
            Layout.fillWidth: true
            spacing: T.gap / 2
            Repeater {
                model: person.roles
                Rectangle {
                    required property string modelData
                    width: Math.min(role.implicitWidth + T.pad, person.width)
                    height: role.implicitHeight + T.gap / 2
                    radius: T.pill
                    color: T.accent
                    LabelText {
                        id: role
                        anchors.centerIn: parent
                        width: Math.min(implicitWidth, parent.width - T.gap)
                        text: parent.modelData
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: T.ink
                        font.pixelSize: T.small
                        font.weight: Font.DemiBold
                    }
                }
            }
        }
    }
}
