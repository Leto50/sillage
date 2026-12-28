import QtQuick
import QtQuick.Controls

// The colours, the glass and the movements of the window.
SettingsTab {
    id: page
    required property PageGlass glass

    // One line of the page for a setting with a few values, for one that is on or off, and for one
    // that moves along a range.
    component Pick: SettingLine {
        id: pick
        required property string key
        property alias choices: segments.choices
        Segments {
            id: segments
            colors: pick.colors
            prefix: pick.key + "-"
            label: pick.text
            note: pick.note
            low: true
            current: String(T.theme[pick.key])
            onChosen: value => systemApp.setPreference(pick.key, value)
        }
    }
    component Option: SettingLine {
        id: option
        required property string key
        // The two values of a setting that is not a plain yes or no.
        property var states: [true, false]
        Toggle {
            objectName: "toggle-" + option.key
            label: option.text
            on: T.theme[option.key] === option.states[0]
            onClicked: systemApp.setPreference(option.key, option.states[on ? 1 : 0])
        }
    }
    component Adjustment: SettingLine {
        id: adjustment
        required property string key
        readonly property bool moment: key === "glassSeed"
        Scrub {
            id: slider
            objectName: "slider-" + adjustment.key
            colors: adjustment.colors
            Accessible.name: adjustment.text
            width: Math.min(226, adjustment.width * 0.45)
            height: 37
            anchored: true
            to: adjustment.moment ? page.glass.cycle - 1 : 100
            stepSize: adjustment.moment ? 100 : 1
            value: T.theme[adjustment.key]
            onCommit: number => systemApp.setPreference(adjustment.key, Math.min(to, number))
        }
        // Preview the folds while dragging. Only commit the final position.
        Binding {
            target: page.glass
            property: "previewSeed"
            when: adjustment.moment && adjustment.visible && slider.pressed
            value: Math.round(slider.value)
        }
        LabelText {
            anchors.verticalCenter: parent.verticalCenter
            width: 44
            horizontalAlignment: Text.AlignRight
            color: adjustment.colors.dim
            text: adjustment.moment ? T.clock(slider.value / 1000) : qsTr("%1%").arg(Math.round(slider.value))
        }
    }

    SettingRow {
        name: qsTr("Theme")
        note: qsTr("The colors of the whole window.")
        PictureChoices {
            label: qsTr("Theme")
            prefix: "mode-"
            current: T.theme.mode
            options: [
                {value: "dark", text: qsTr("Dark"), look: {ground: "dark"}},
                {value: "light", text: qsTr("Light"), look: {ground: "light"}},
                {value: "custom", text: qsTr("Custom"), look: {ground: "custom"}}
            ]
            onChosen: value => systemApp.setPreference("mode", value)
        }
    }
    SettingRow {
        name: qsTr("Columns")
        note: qsTr("The background of navigation and of the panels.")
        PictureChoices {
            label: qsTr("Columns")
            prefix: "columnStyle-"
            current: T.theme.columnStyle
            options: [
                {value: "satin", text: qsTr("Satin glass"), look: {}},
                {value: "solid", text: qsTr("Solid"), look: {columns: "solid"}},
                {value: "duo", text: qsTr("Amber and blue"), look: {columns: "duo"}}
            ]
            onChosen: value => systemApp.setPreference("columnStyle", value)
        }
    }
    SettingRow {
        name: qsTr("Glass")
        note: qsTr("The pattern behind the pages.")
        Pick {
            key: "glassMode"
            text: qsTr("Pattern")
            note: !page.glass.accelerated ? qsTr("This renderer uses a static gradient.")
                : T.theme.glassMode === "random" ? qsTr("A new one each time Sillage opens.")
                : T.theme.glassMode === "animated" && !T.fullMotion ? qsTr("Moves only with full animations.") : ""
            choices: [{value: "fixed", text: qsTr("Fixed")}, {value: "random", text: qsTr("Random")},
                      {value: "animated", text: qsTr("Animated")}]
        }
        Adjustment {
            visible: T.theme.glassMode === "fixed"
            text: qsTr("Position")
            key: "glassSeed"
        }
        SettingLine {
            visible: T.theme.glassMode !== "fixed"
            Row {
                spacing: 26
                TextAction {
                    colors: page.colors
                    objectName: "shuffleGlass"
                    visible: T.theme.glassMode === "random"
                    glyph: "shuffle"
                    text: qsTr("New pattern")
                    onClicked: page.glass.shuffle()
                }
                TextAction {
                    colors: page.colors
                    objectName: "keepGlass"
                    glyph: "check"
                    text: qsTr("Keep this pattern")
                    onClicked: page.glass.keep()
                }
            }
        }
        Adjustment {
            text: qsTr("Reflection")
            key: "reflectionStrength"
        }
        Adjustment {
            text: qsTr("Tint")
            key: "tintStrength"
        }
    }
    SettingRow {
        name: qsTr("Accent")
        note: qsTr("Buttons, selection and playback.")
        Flow {
            width: parent.width
            spacing: T.apart
            Repeater {
                model: T.swatches
                AbstractButton {
                    id: swatch
                    required property string modelData
                    readonly property bool active: T.accent == modelData
                    objectName: "accent-" + modelData
                    width: 39
                    height: 39
                    hoverEnabled: true
                    focusPolicy: Qt.TabFocus
                    // For assistive tools, as in `Toggle`.
                    checkable: true
                    checked: active
                    onToggled: Qt.callLater(agree)
                    function agree() {
                        checked = Qt.binding(() => active);
                    }
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: qsTr("Accent %1").arg(modelData)
                    Accessible.onToggleAction: clicked()
                    Keys.onReturnPressed: clicked()
                    Keys.onEnterPressed: clicked()
                    onClicked: systemApp.setPreference("accent", modelData)
                    HoverHandler {
                        cursorShape: Qt.PointingHandCursor
                    }
                    Rectangle {
                        anchors.centerIn: parent
                        width: 30
                        height: width
                        radius: width / 2
                        color: swatch.modelData
                        border.width: T.border
                        border.color: Qt.rgba(0, 0, 0, 0.2)
                    }
                    Rectangle {
                        anchors.fill: parent
                        visible: swatch.active || swatch.visualFocus || swatch.hovered
                        radius: width / 2
                        color: "transparent"
                        border.width: 2
                        border.color: swatch.visualFocus ? page.colors.focusRing
                            : swatch.active ? page.colors.text : page.colors.hair
                    }
                }
            }
            TextAction {
                colors: page.colors
                objectName: "themeAccent"
                leftPadding: 14
                height: 39
                text: qsTr("Theme color")
                onClicked: systemApp.setPreference("accent", "")
            }
        }
    }
    SettingRow {
        name: qsTr("Covers")
        note: qsTr("What the music changes in the window.")
        Option {
            key: "showBackdrop"
            text: qsTr("Page background from the cover")
        }
        Option {
            visible: !T.solidColumns && T.theme.showBackdrop
            key: "columnTint"
            states: ["playback", "theme"]
            text: qsTr("Columns in the colors of what plays")
        }
        Option {
            key: "blur"
            text: qsTr("Blur")
        }
    }
    SettingRow {
        name: qsTr("Motion")
        Pick {
            key: "motion"
            text: qsTr("Animations")
            choices: [{value: "off", text: qsTr("Off")}, {value: "reduced", text: qsTr("Reduced")},
                      {value: "full", text: qsTr("Full")}]
        }
        Pick {
            visible: T.theme.motion !== "off"
            key: "speed"
            text: qsTr("Speed")
            choices: [{value: "fast", text: qsTr("Fast")}, {value: "normal", text: qsTr("Normal")},
                      {value: "slow", text: qsTr("Slow")}]
        }
    }
    SettingRow {
        name: qsTr("Custom values")
        note: qsTr("Replaces a value of the theme.")
        ThemeValues {
            width: parent.width
        }
        // Which file is in use, and which values it or the fields above cannot give.
        LabelText {
            objectName: "themeDiagnostics"
            width: parent.width
            visible: T.theme.mode === "custom" || systemApp.themeDiagnostics.length > 0
            topPadding: 12
            text: [systemApp.themePath].concat(systemApp.themeDiagnostics).join("\n")
            textFormat: Text.PlainText
            wrapMode: Text.WrapAnywhere
            color: page.colors.dim
            font.pixelSize: 13
        }
    }
    SettingRow {
        Flow {
            width: parent.width
            spacing: 26
            TextAction {
                colors: page.colors
                objectName: "reloadTheme"
                glyph: "refresh-cw"
                text: qsTr("Reload the theme file")
                onClicked: systemApp.reload()
            }
            TextAction {
                colors: page.colors
                objectName: "useThemeFile"
                text: qsTr("Use the file values")
                onClicked: systemApp.resetAppearance(true)
            }
            TextAction {
                colors: page.colors
                objectName: "resetAppearance"
                text: qsTr("Restore defaults")
                onClicked: {
                    T.showSidebar = true;
                    systemApp.resetAppearance(false);
                }
            }
        }
    }
}
