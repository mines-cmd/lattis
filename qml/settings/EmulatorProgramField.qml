pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ColumnLayout {
    id: root

    required property var emulator
    property string title: qsTr("Program")

    signal saved(string error)

    spacing: Theme.layout.spacingSmall

    function save(value) {
        root.saved(SettingUndo.save(qsTr("%1 program").arg(root.emulator.name), "emulator", root.emulator.id,
                                    "path", root.emulator.path, value))
    }

    SectionTitle { text: root.title }
    PathField {
        Layout.fillWidth: true
        path: root.emulator.path
        copyValue: path !== "" ? path : root.emulator.found ? root.emulator.install : ""
        missingText: root.emulator.found && root.emulator.install !== "" ? root.emulator.install
                   : root.emulator.found ? qsTr("Found automatically")
                                         : qsTr("Not found; choose the program")
        missingColor: Theme.controls.placeholderColor
        editable: true
        kind: "file"
        onCommitted: path => root.save(path)

        SettingsButton {
            text: qsTr("Browse")
            tip: qsTr("Choose the emulator's program or AppImage")
            onClicked: pathDialog.active = true

            // Here rather than in the layouts, where an empty Loader would still take a spacing.
            Loader {
                id: pathDialog
                active: false
                sourceComponent: ProgramDialog {
                    title: qsTr("Choose %1's program").arg(root.emulator.name)
                    onPicked: path => root.save(path)
                    onClosed: pathDialog.active = false
                }
            }
        }
        SettingsButton {
            visible: root.emulator.path !== ""
            text: qsTr("Detect automatically")
            tip: qsTr("Forget this path and look for the Flatpak, the program or an AppImage")
            onClicked: root.save("")
        }
    }
    Label {
        readonly property bool noProgram: !root.emulator.preset && !root.emulator.found && root.emulator.path === ""
                                          && root.emulator.flatpak === ""
        visible: root.emulator.pathMissing || noProgram
        Layout.fillWidth: true
        text: noProgram ? qsTr("Choose its program, or give its Flatpak app id below.")
            : root.emulator.found ? qsTr("Nothing is at this path, so the one found automatically is used.")
                                  : qsTr("Nothing is at this path.")
        color: Theme.settingsWindow.installMissing
        font.pixelSize: Theme.controls.descriptionFontSize
        wrapMode: Text.WordWrap
    }
}
