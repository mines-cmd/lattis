pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
SettingsPage {
    id: root

    readonly property string description: qsTr("Show the Epic games you have in Heroic, and launch them through it.")

    contentSpacing: Theme.layout.spacing

    signal message(string text, var link)

    readonly property var heroic: Library.heroic

    function setFolder(path) {
        root.errorText = SettingUndo.save(qsTr("Heroic folder"), "heroic", "", "path", root.heroic.path, path)
    }

    function set(key, value) {
        root.errorText = Library.setHeroicValue(key, value)
        return root.errorText === ""
    }

    function setWholeLibrary(on) {
        if (set("whole_library", on) && !on) {
            message(qsTr("The games that aren't installed are gone from the library"), {
                text: qsTr("Undo"),
                isUndo: true,
                merge: "heroic/whole_library",
                run: () => root.setWholeLibrary(true)
            })
        }
    }

    component SwitchRow: RowLayout {
        property alias label: name.text
        property alias checked: control.checked
        signal toggled(bool on)

        Layout.fillWidth: true
        spacing: Theme.layout.spacing

        Label {
            id: name
            Layout.fillWidth: true
            color: Theme.controls.labelColor
            font.pixelSize: Theme.controls.labelFontSize
        }
        SettingsSwitch {
            id: control
            onToggled: parent.toggled(checked)
        }
    }

    extras: LazyFolderDialog {
        id: folderDialog
        onPicked: path => root.setFolder(path)
    }

    SettingsNote {
        Layout.fillWidth: true
        text: qsTr("Heroic stays in charge of installing, updating, Wine and cloud saves. "
                   + "Lattis only reads its files, and changes nothing in them.")
    }
    SettingsCard {
        SwitchRow {
            label: qsTr("Import Epic games")
            checked: root.heroic.enabled
            onToggled: on => root.set("enabled", on)
        }
        SettingsNote {
            Layout.fillWidth: true
            text: root.heroic.status
            color: root.heroic.problem ? Theme.controls.problemsText : Theme.controls.descriptionColor
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.layout.spacing
            enabled: root.heroic.enabled
            spacing: Theme.layout.spacing / 2

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.layout.spacing

                Label {
                    text: qsTr("Folder")
                    color: Theme.controls.labelColor
                    font.pixelSize: Theme.controls.labelFontSize
                }
                Label {
                    visible: root.heroic.found && root.heroic.path === ""
                    Layout.fillWidth: true
                    text: qsTr("found automatically")
                    color: Theme.settingsWindow.markerColor
                    font.pixelSize: Theme.settingsWindow.markerFontSize
                    elide: Text.ElideRight
                }
            }
            PathField {
                Layout.fillWidth: true
                path: root.heroic.found ? root.heroic.root : root.heroic.path
                editable: true
                onCommitted: path => root.setFolder(path)
                onCopied: root.message(qsTr("Copied"), undefined)
                missingText: root.heroic.enabled ? qsTr("Not found") : qsTr("Not looked for")
                missingColor: root.heroic.problem ? Theme.controls.problemsText
                                                  : Theme.controls.descriptionColor

                SettingsButton {
                    visible: root.heroic.path !== ""
                    text: qsTr("Find automatically")
                    tip: qsTr("Look in ~/.config/heroic, then the Flatpak's folder")
                    onClicked: root.setFolder("")
                }
                SettingsButton {
                    text: qsTr("Change")
                    tip: qsTr("Choose Heroic's folder: the one with store_cache in it")
                    onClicked: folderDialog.active = true
                }
            }
        }
    }

    SettingsCard {
        enabled: root.heroic.enabled

        SwitchRow {
            label: qsTr("Import the whole library")
            checked: root.heroic.wholeLibrary
            onToggled: on => root.setWholeLibrary(on)
        }
        SettingsNote {
            Layout.fillWidth: true
            text: qsTr("Also list the games you own that aren't installed, from what Heroic last read "
                       + "from your account. They show as not installed, and Install hands them to Heroic.")
        }
    }

    SettingsCard {
        enabled: root.heroic.enabled

        SwitchRow {
            label: qsTr("Check for updates daily")
            checked: root.heroic.checkUpdates
            enabled: GameRunner.legendaryFound()
            onToggled: on => root.set("check_updates", on)
        }
        SettingsNote {
            Layout.fillWidth: true
            text: GameRunner.legendaryFound()
                  ? qsTr("Once a day, Heroic's Legendary asks Epic whether your installed games have a "
                         + "newer build, so the update chip and arrow are right even when Heroic hasn't "
                         + "been opened. It contacts Epic, and changes nothing in your games.")
                  : qsTr("Needs Heroic's own Legendary, which isn't found. A Flatpak Heroic keeps it out of reach.")
        }
    }

    SettingsButton {
        enabled: root.heroic.found && root.heroic.programFound
        text: qsTr("Open Heroic")
        onClicked: root.errorText = GameRunner.openHeroic()
    }
}
