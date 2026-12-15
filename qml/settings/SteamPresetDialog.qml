pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    carded: true
    size: "medium"
    title: editing === "" ? qsTr("New preset") : qsTr("Edit %1").arg(name)

    // The id of the preset being edited; empty for a new one.
    property string editing
    property string name
    property string failure

    readonly property var check: Library.checkSteamPreset(editing, nameField.text, noteField.text,
                                                          envArea.text, wrapperField.text, argsField.text)

    signal saved(string text)

    function openNew() {
        editing = ""
        name = ""
        failure = ""
        nameField.text = ""
        noteField.text = ""
        envArea.text = ""
        wrapperField.text = ""
        argsField.text = ""
        open()
        nameField.forceActiveFocus()
    }

    function openEdit(preset) {
        editing = preset.id
        name = preset.name
        failure = ""
        nameField.text = preset.name
        noteField.text = preset.note
        envArea.text = preset.envText
        wrapperField.text = preset.wrapperText
        argsField.text = preset.argsText
        open()
        nameField.forceActiveFocus()
    }

    function save() {
        if (!check.ok)
            return
        failure = Library.saveSteamPreset(editing, nameField.text, noteField.text, envArea.text,
                                          wrapperField.text, argsField.text)
        if (failure !== "")
            return
        close()
        saved(editing === "" ? qsTr("Added %1").arg(nameField.text.trim()) : qsTr("Saved %1").arg(nameField.text.trim()))
    }

    component Problem: PlainLabel {
        Layout.fillWidth: true
        visible: text !== ""
        wrapMode: Text.WordWrap
        color: Theme.controls.problemsText
        font.pixelSize: Theme.controls.descriptionFontSize
    }

    component FieldLabel: RowLayout {
        property string label
        property string hint

        Layout.fillWidth: true
        spacing: Theme.layout.spacing
        DialogFieldLabel { text: parent.label }
        Label {
            Layout.fillWidth: true
            text: parent.hint
            color: Theme.gameEditor.hintColor
            font.pixelSize: Theme.gameEditor.hintFontSize
            elide: Text.ElideRight
        }
    }

    DialogColumnCard {
        spacing: Theme.layout.spacingSmall

        FieldLabel { label: qsTr("Name") }
        SettingsTextField {
            id: nameField
            Layout.fillWidth: true
            maximumLength: Theme.maxNameLength
            placeholderText: qsTr("What the check box says")
            invalid: root.check.nameError !== ""
            KeyNavigation.tab: noteField
        }
        Problem { text: root.check.nameError }

        FieldLabel {
            Layout.topMargin: Theme.layout.spacing
            label: qsTr("Description")
            hint: qsTr("optional")
        }
        SettingsTextField {
            id: noteField
            Layout.fillWidth: true
            maximumLength: 120
            placeholderText: qsTr("What it does, and what it needs")
            KeyNavigation.tab: envArea
            KeyNavigation.backtab: nameField
        }

        FieldLabel {
            Layout.topMargin: Theme.layout.spacing
            label: qsTr("Environment variables")
            hint: qsTr("one per line")
        }
        SettingsTextArea {
            id: envArea
            Layout.fillWidth: true
            placeholderText: qsTr("NAME=value")
            invalid: root.check.envError !== ""
            KeyNavigation.tab: wrapperField
            KeyNavigation.backtab: noteField
        }
        Problem { text: root.check.envError }

        FieldLabel {
            Layout.topMargin: Theme.layout.spacing
            label: qsTr("Wrapper")
            hint: qsTr("runs before the game")
        }
        SettingsTextField {
            id: wrapperField
            Layout.fillWidth: true
            font.family: Theme.font.monoFamily
            font.pixelSize: Theme.controls.descriptionFontSize
            placeholderText: qsTr("gamemoderun")
            invalid: root.check.wrapperError !== ""
            KeyNavigation.tab: argsField
            KeyNavigation.backtab: envArea
        }
        Problem { text: root.check.wrapperError }

        FieldLabel {
            Layout.topMargin: Theme.layout.spacing
            label: qsTr("Arguments")
            hint: qsTr("added after the game")
        }
        SettingsTextField {
            id: argsField
            Layout.fillWidth: true
            font.family: Theme.font.monoFamily
            font.pixelSize: Theme.controls.descriptionFontSize
            placeholderText: qsTr("-windowed")
            invalid: root.check.argsError !== ""
            KeyNavigation.backtab: wrapperField
            onAccepted: root.save()
        }
        Problem { text: root.check.argsError }

        Rectangle {
            visible: root.check.adds
            Layout.fillWidth: true
            Layout.topMargin: Theme.layout.spacing
            implicitHeight: previewColumn.implicitHeight + 2 * Theme.layout.spacing
            radius: Theme.controls.inputRadius
            color: Theme.controls.inputBackground
            border.color: Theme.controls.inputBorder
            border.width: Theme.controls.inputBorderWidth

            ColumnLayout {
                id: previewColumn
                anchors.fill: parent
                anchors.margins: Theme.layout.spacing
                anchors.leftMargin: Theme.layout.spacing * 1.5
                anchors.rightMargin: Theme.layout.spacing * 1.5
                spacing: 2
                Label {
                    text: qsTr("A game's launch options get")
                    color: Theme.gameEditor.hintColor
                    font.pixelSize: Theme.gameEditor.hintFontSize
                }
                PlainLabel {
                    Layout.fillWidth: true
                    text: root.check.launch
                    color: Theme.controls.inputText
                    font.family: Theme.font.monoFamily
                    font.pixelSize: Theme.controls.descriptionFontSize
                    wrapMode: Text.WrapAnywhere
                }
            }
        }
        Problem { text: root.failure }
    }

    footerStart: [
        Label {
            visible: !root.check.adds
            text: qsTr("Adds nothing yet")
            color: Theme.gameEditor.hintColor
            font.pixelSize: Theme.gameEditor.hintFontSize
        }
    ]
    footer: [
        SettingsButton { text: qsTr("Cancel"); onClicked: root.close() },
        SettingsButton {
            primary: true
            text: root.editing === "" ? qsTr("Create") : qsTr("Save")
            enabled: root.check.ok
            onClicked: root.save()
        }
    ]
}
