pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
SettingsPage {
    id: root

    readonly property string description: qsTr("Your Epic games launch through Heroic. Heroic installs them and keeps their cloud saves.")

    signal message(string text, var link)
    signal showPresets()

    readonly property var heroic: Library.heroic
    readonly property bool legendary: GameRunner.legendaryFound()
    readonly property real dividerGap: Math.max(0, Theme.settingsWindow.cardPadding
                                                 + Theme.settingsWindow.rowPadding - Theme.layout.spacing)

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

    function reveal(item) {
        if (item === "presets")
            Qt.callLater(() => root.flickable.contentY = Math.max(0, root.flickable.contentHeight - root.flickable.height))
    }

    extras: LazyFolderDialog {
        id: folderDialog
        onPicked: path => root.setFolder(path)
    }

    SettingsSectionHeader { text: qsTr("Installed games") }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("They launch through Heroic and keep the play time it records.")
    }
    SettingsCard {
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing * 1.5
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Label {
                    Layout.fillWidth: true
                    text: qsTr("Import installed games")
                    color: Theme.controls.labelColor
                    font.pixelSize: Theme.controls.labelFontSize
                }
                SettingsNote {
                    Layout.fillWidth: true
                    text: !root.heroic.enabled ? qsTr("Off: Epic games show as not installed.")
                          : root.heroic.problem || !root.heroic.found ? root.heroic.status
                          : qsTr("%n found", "", root.heroic.installed)
                    color: root.heroic.enabled && (root.heroic.problem || !root.heroic.found)
                           ? Theme.controls.problemsText : Theme.controls.descriptionColor
                }
            }
            SettingsSwitch {
                checked: root.heroic.enabled
                onToggled: root.set("enabled", checked)
            }
        }

        SettingsDivider {
            outset: true
            visible: Theme.settingsWindow.rowDividers
            Layout.topMargin: root.dividerGap
        }

        SettingsField {
            Layout.topMargin: root.dividerGap
            label: qsTr("Heroic folder")
            marked: root.heroic.found && root.heroic.path === ""
            enabled: root.heroic.enabled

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

    SettingsSectionHeader { text: qsTr("Owned games") }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Show the games you own on Epic, even when they aren't installed.")
    }
    SettingsCard {
        enabled: root.heroic.found

        SettingsLabeledRow {
            label: qsTr("Show games that aren't installed")
            note: root.heroic.found && root.heroic.scanOwned > root.heroic.scanInstalled
                  ? qsTr("%n more. Install hands the download to Heroic.", "", root.heroic.scanOwned - root.heroic.scanInstalled)
                  : qsTr("Install hands the download to Heroic.")

            SettingsSwitch {
                checked: root.heroic.wholeLibrary
                onToggled: root.setWholeLibrary(checked)
            }
        }
    }

    SettingsSectionHeader { text: qsTr("Updates") }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("So the update chip is right even when Heroic hasn't been opened.")
    }
    SettingsCard {
        enabled: root.heroic.found

        SettingsLabeledRow {
            label: qsTr("Check for updates daily")
            note: root.legendary ? qsTr("Heroic's Legendary asks Epic. Nothing in your games changes.")
                                 : qsTr("Needs Heroic's own Legendary, which a Flatpak keeps out of reach.")

            SettingsSwitch {
                checked: root.heroic.checkUpdates
                enabled: root.legendary
                onToggled: root.set("check_updates", checked)
            }
        }
    }

    // Stays live when Heroic is off or missing: the ticks are a setting of Lattis.
    SettingsSectionHeader { text: qsTr("Launch presets") }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Ticked ones start on in new Epic games.")
    }
    SettingsCard {
        Repeater {
            model: Library.steam.presets
            PresetDefaultRow {
                required property var modelData
                Layout.fillWidth: true
                entry: modelData
                key: "heroic_default_presets"
                onFailed: error => root.errorText = error
            }
        }
        SettingsDivider {
            outset: true
            visible: Theme.settingsWindow.rowDividers
            Layout.topMargin: root.dividerGap
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: root.dividerGap
            spacing: Theme.layout.spacing
            SettingsNote {
                Layout.fillWidth: true
                text: qsTr("Edit them, add your own, or see which games use them.")
            }
            SettingsButton {
                text: qsTr("Manage presets")
                iconPath: Icons.chevronRight
                iconTrailing: true
                onClicked: root.showPresets()
            }
        }
    }

    SettingsButton {
        Layout.topMargin: Theme.layout.spacing
        enabled: root.heroic.found && root.heroic.programFound
        text: qsTr("Open Heroic")
        onClicked: root.errorText = GameRunner.openHeroic()
    }
}
