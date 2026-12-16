pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    carded: hasChoices && trashless === ""
    size: "small"
    title: trashless !== "" ? qsTr("Delete it permanently?") : qsTr("Remove %1?").arg(manager.name ?? "")

    property var manager: ({})
    property var choices: ({})
    property string filesSize: ""
    property string prefixSize: ""
    property string trashless: ""
    readonly property string key: "mod-manager:" + (manager.id ?? "")
    readonly property bool running: GameRunner.runningManagers.includes(manager.id ?? "")
    readonly property bool filesOffered: (choices.installDir ?? "") !== ""
    readonly property bool prefixOffered: (choices.prefix ?? "") !== ""
    readonly property bool shortcutOffered: choices.shortcut ?? false
    readonly property bool hasChoices: filesOffered || prefixOffered || shortcutOffered
    // From the choices, not the boxes' visibility: the boxes are out of sight while asking
    // about a folder there's no trash for.
    readonly property bool deletesFiles: filesBox.checked && filesOffered && (choices.installDirRefused ?? "") === ""
    readonly property bool deletesPrefix: prefixBox.checked && prefixOffered
    readonly property bool removesShortcut: shortcutOffered && (deletesFiles || steamBox.checked)

    signal done

    function ask(m) {
        manager = m
        filesSize = ""
        prefixSize = ""
        trashless = ""
        error.text = ""
        filesBox.checked = false
        prefixBox.checked = false
        choices = Library.modManagerUninstallChoices(m.id)
        steamBox.checked = choices.shortcut ?? false
        open()
    }

    function run(permanent) {
        const r = GameRunner.removeModManager(manager.id, deletesFiles, deletesPrefix, removesShortcut, permanent)
        if (r.trashless) {
            trashless = r.trashless
            return
        }
        trashless = ""
        if (r.error) {
            error.text = r.error
            return
        }
        close()
        done()
    }

    width: Math.min(Theme.gameEditor.uninstallWidth, parent.width - 2 * Theme.gameEditor.padding)
    closePolicy: Popup.CloseOnEscape

    Connections {
        target: Library
        function onUninstallSizes(id, installDir, prefix) {
            if (id !== root.key)
                return
            root.filesSize = installDir
            root.prefixSize = prefix
        }
    }

    DialogCallout {
        shown: root.trashless !== ""
        kind: "warning"
        lead: qsTr("There's no trash for %1,").arg(root.trashless)
        text: qsTr("so it can only be deleted for good. This can't be undone.")
    }

    ColumnLayout {
        visible: root.trashless === ""
        Layout.fillWidth: true
        spacing: Theme.gameEditor.rowSpacing

        DialogCallout {
            shown: root.running
            kind: "warning"
            lead: qsTr("%1 is running.").arg(root.manager.name ?? "")
            text: qsTr("Close it to remove it.")
        }

        PlainLabel {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.gameEditor.labelColor
            text: qsTr("%1 is taken out of Lattis. The games it mods keep their files and prefixes.")
                      .arg(root.manager.name ?? "")
        }

        DialogFieldLabel {
            visible: root.hasChoices
            text: qsTr("Also")
        }
        DialogColumnCard {
            visible: root.hasChoices
            padding: 0
            spacing: 0

            ColumnLayout {
                visible: root.shortcutOffered
                Layout.fillWidth: true
                Layout.margins: Theme.gameEditor.cardPadding
                spacing: Theme.layout.spacingSmall

                SettingsCheckBox {
                    id: steamBox
                    enabled: !root.deletesFiles
                    text: qsTr("Remove its shortcut from Steam")
                }
                DialogHint {
                    text: root.removesShortcut
                          ? (root.deletesFiles ? qsTr("It goes with the folder: nothing would be left for it to run.")
                                               : qsTr("Its Proton setting goes too."))
                          : qsTr("Steam keeps it as it is, with its Proton setting; Settings → Steam → “Add existing "
                                 + "shortcuts…” brings it back.")
                }
            }

            SettingsDivider { visible: root.shortcutOffered && root.filesOffered }

            ColumnLayout {
                visible: root.filesOffered
                Layout.fillWidth: true
                Layout.margins: Theme.gameEditor.cardPadding
                spacing: Theme.layout.spacingSmall

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.layout.spacing

                    SettingsCheckBox {
                        id: filesBox
                        Layout.fillWidth: true
                        visible: (root.choices.installDirRefused ?? "") === ""
                        text: qsTr("Delete its folder")
                        onToggled: if (checked) steamBox.checked = true
                    }
                    DialogFieldLabel {
                        Layout.fillWidth: true
                        visible: !filesBox.visible
                        text: qsTr("Its folder")
                    }
                    DialogFieldLabel {
                        visible: filesBox.visible
                        text: root.filesSize !== "" ? root.filesSize : qsTr("Adding up…")
                        color: Theme.gameEditor.hintColor
                        font.pixelSize: Theme.gameEditor.hintFontSize
                    }
                }
                DialogPathHint {
                    indented: filesBox.visible
                    text: root.choices.installDir ?? ""
                }
                DialogHint {
                    indented: filesBox.visible
                    visible: (root.choices.installDirRefused ?? "") !== ""
                    text: qsTr("It stays: %1.").arg(root.choices.installDirRefused ?? "")
                }
            }

            SettingsDivider { visible: root.prefixOffered && (root.shortcutOffered || root.filesOffered) }

            ColumnLayout {
                visible: root.prefixOffered
                Layout.fillWidth: true
                Layout.margins: Theme.gameEditor.cardPadding
                spacing: Theme.layout.spacingSmall

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.layout.spacing

                    SettingsCheckBox {
                        id: prefixBox
                        Layout.fillWidth: true
                        text: qsTr("Delete its Wine prefix")
                    }
                    DialogFieldLabel {
                        text: root.prefixSize !== "" ? root.prefixSize : qsTr("Adding up…")
                        color: Theme.gameEditor.hintColor
                        font.pixelSize: Theme.gameEditor.hintFontSize
                    }
                }
                DialogPathHint {
                    text: root.choices.prefix ?? ""
                }
                DialogHint {
                    text: qsTr("It holds the manager's own settings.")
                }
            }
        }

        DialogCallout {
            shown: root.deletesFiles || root.deletesPrefix
            kind: "safe"
            lead: qsTr("Goes to the trash.")
            text: qsTr("You can restore it from there.")
        }
    }

    Label {
        id: error
        visible: text !== ""
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.errorColor
        text: ""
    }
    footer: [
        SettingsButton {
            text: qsTr("Cancel")
            onClicked: root.close()
        },
        SettingsButton {
            text: root.trashless !== "" ? qsTr("Delete permanently") : qsTr("Remove")
            danger: true
            enabled: !root.running
            onClicked: root.run(root.trashless !== "")
        }
    ]
}
