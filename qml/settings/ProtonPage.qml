pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
SettingsPage {
    id: root

    readonly property string description: qsTr("What new Proton games start with.")

    signal message(string text, var link)
    signal failed(string title, string error)
    signal showPresets()

    readonly property var steam: Library.steam

    function set(key, value) {
        root.errorText = Library.setSteamValue(key, value)
    }

    readonly property bool busy: (prefixMove.item as PrefixMoveDialog)?.busy ?? false
    // The games whose prefix could move to the default folder.
    property int movablePrefixes

    // Asks the disk about each Proton game, so only while the page is on screen.
    function countMovablePrefixes() {
        if (visible)
            movablePrefixes = Library.prefixMoveCandidates().filter(c => c.state !== "blocked").length
    }

    function openPrefixMove() {
        prefixMove.active = true
        const dialog = prefixMove.item as PrefixMoveDialog
        dialog.ask()
    }

    function prefixMoveStep(step) {
        if (step === "open")
            openPrefixMove()
        else
            (prefixMove.item as PrefixMoveDialog)?.screenshotStep(step)
    }

    Component.onCompleted: Qt.callLater(countMovablePrefixes)
    onVisibleChanged: Qt.callLater(countMovablePrefixes)

    Connections {
        target: Library
        function onSteamChanged() { Qt.callLater(root.countMovablePrefixes) }
        function onGamesChanged() { Qt.callLater(root.countMovablePrefixes) }
    }
    Connections {
        target: Library.prefixBatch
        function onFinished() { Qt.callLater(root.countMovablePrefixes) }
    }
    Connections {
        target: Library.prefixMove
        function onFinished() { Qt.callLater(root.countMovablePrefixes) }
    }
    Connections {
        target: GameRunner
        function onRunningChanged() { Qt.callLater(root.countMovablePrefixes) }
    }

    // Why the folder picked was refused, shown under it.
    property string prefixRefusal

    function setPrefixFolder(path) {
        prefixRefusal = SettingUndo.save(qsTr("Prefixes folder"), "steam", "", "prefix_folder",
                                         steam.prefixFolder, path)
    }

    property string installRefusal

    function setInstallFolder(path) {
        installRefusal = SettingUndo.save(qsTr("Install folder"), "steam", "", "install_folder",
                                          steam.installFolder, path)
    }

    function chooseInstallFolder() {
        const folder = Library.installFolderFor("").folder
        installDialog.startFolder = folder.slice(0, folder.lastIndexOf("/"))
        installDialog.active = true
    }

    function choosePrefixFolder() {
        const path = Library.prefixFolderState(steam.prefixFolder).path
        prefixDialog.startFolder = path === "" ? "" : path.slice(0, path.lastIndexOf("/"))
        prefixDialog.active = true
    }

    extras: [
        Loader {
            id: prefixMove
            active: false
            sourceComponent: PrefixMoveDialog {
                onMessage: text => root.message(text, null)
                onFailed: (title, error) => root.failed(title, error)
                onClosed: root.countMovablePrefixes()
            }
        },
        LazyFolderDialog {
            id: installDialog
            title: qsTr("Choose the folder games are installed into")
            onPicked: path => root.setInstallFolder(path)
        },
        LazyFolderDialog {
            id: prefixDialog
            title: qsTr("Choose the default prefixes folder")
            onPicked: path => root.setPrefixFolder(path)
        }
    ]

    readonly property real dividerGap: Math.max(0, Theme.settingsWindow.cardPadding
                                                 + Theme.settingsWindow.rowPadding - Theme.layout.spacing)

    SettingsSectionHeader { text: qsTr("New games") }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("What a game starts with when you add it. Its Properties can change it later.")
    }
    SettingsCard {
        SettingsLabeledRow {
            label: qsTr("Run with")
            note: root.steam.found ? qsTr("Steam keeps the play time. umu-launcher needs no Steam.")
                                   : qsTr("Steam isn't installed, so new games use umu-launcher.")

            SegmentedToggle {
                accessibleName: qsTr("Run new Proton games with")
                choices: [{ id: "steam", text: qsTr("Steam") },
                          { id: "umu", text: qsTr("umu-launcher") }]
                current: root.steam.defaultRunWith
                onPicked: id => root.set("default_run_with", id)
            }
        }

        SettingsDivider {
            outset: true
            visible: Theme.settingsWindow.rowDividers
            Layout.topMargin: root.dividerGap
        }

        SettingsLabeledRow {
            Layout.topMargin: root.dividerGap
            label: qsTr("Proton version")
            enabled: root.steam.found

            SettingsComboBox {
                readonly property var names: {
                    const n = [""].concat(root.steam.tools.map(t => t.name))
                    if (root.steam.defaultProton !== "" && !n.includes(root.steam.defaultProton))
                        n.push(root.steam.defaultProton)
                    return n
                }
                model: names.map((name, i) => i === 0
                                 ? qsTr("Steam's default (%1)").arg(root.steam.steamDefaultProton)
                                 : root.steam.tools.find(t => t.name === name)?.displayName
                                   ?? qsTr("%1 (not installed)").arg(name))
                currentIndex: Math.max(0, names.indexOf(root.steam.defaultProton))
                onActivated: index => root.set("default_proton", names[index])
            }
        }
    }

    SettingsSectionHeader { text: qsTr("Launch presets") }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Ticked ones start on in new Proton games.")
    }
    SettingsCard {
        Repeater {
            model: root.steam.presets
            PresetDefaultRow {
                required property var modelData
                Layout.fillWidth: true
                entry: modelData
                key: "default_proton_presets"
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
                text: qsTr("Add your own, edit them, or change the games you already have.")
            }
            SettingsButton {
                text: qsTr("Manage presets")
                iconPath: Icons.chevronRight
                iconTrailing: true
                onClicked: root.showPresets()
            }
        }
    }

    SettingsSectionHeader { text: qsTr("Folders") }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Where new games' files go.")
    }
    SettingsCard {
        SettingsField {
            id: prefixField
            Layout.topMargin: 0
            label: qsTr("Prefixes")
            readonly property var shown: { void root.steam; return Library.prefixFolderState(root.steam.prefixFolder) }

            SettingsNote {
                Layout.fillWidth: true
                text: qsTr("One folder per game.")
            }
            PathField {
                Layout.fillWidth: true
                path: prefixField.shown.path
                editable: true
                mayBeMissing: true
                onCommitted: path => root.setPrefixFolder(path)
                missingText: qsTr("Steam's folder")
                onCopied: root.message(qsTr("Copied"), null)

                SettingsButton {
                    visible: root.steam.prefixFolder !== ""
                    text: qsTr("Use Steam's folder")
                    onClicked: root.setPrefixFolder("")
                }
                SettingsButton {
                    text: qsTr("Change")
                    tip: qsTr("Choose the folder new games' prefixes go in")
                    onClicked: root.choosePrefixFolder()
                }
            }
            SettingsNote {
                Layout.fillWidth: true
                visible: text !== ""
                textFormat: Text.PlainText
                color: Theme.controls.problemsText
                text: root.prefixRefusal !== "" ? root.prefixRefusal
                    : root.steam.prefixFolder === "" ? ""
                    : !prefixField.shown.there
                      ? qsTr("The folder isn't available. Games added now can't launch until its drive is connected.")
                    : prefixField.shown.warning
            }
            SettingsNote {
                Layout.fillWidth: true
                visible: access.visible
                textFormat: Text.PlainText
                color: Theme.controls.problemsText
                text: prefixField.shown.accessText ?? ""
            }
            CommandField {
                id: access
                visible: command !== ""
                command: root.steam.prefixFolder === "" ? "" : (prefixField.shown.accessCommand ?? "")
            }
            SettingsLabeledRow {
                Layout.topMargin: Theme.layout.spacing
                visible: root.steam.prefixFolder !== "" && prefixField.shown.there && root.movablePrefixes > 0
                note: root.movablePrefixes === 1 ? qsTr("1 game keeps its prefix outside this folder.")
                      : qsTr("%1 games keep their prefix outside this folder.").arg(root.movablePrefixes)

                SettingsButton {
                    text: qsTr("Move them here")
                    onClicked: root.openPrefixMove()
                }
            }
        }

        SettingsDivider {
            outset: true
            visible: Theme.settingsWindow.rowDividers
            Layout.topMargin: root.dividerGap
        }

        SettingsField {
            id: installField
            Layout.topMargin: root.dividerGap
            label: qsTr("Installs")
            property var shown: Library.installFolderFor("")

            // Not a binding on root.steam: the compiled one drops a read made only to depend on it.
            Connections {
                target: Library
                function onSteamChanged() { installField.shown = Library.installFolderFor("") }
            }

            SettingsNote {
                Layout.fillWidth: true
                text: qsTr("Games installed from an installer go in a folder named after them.")
            }
            PathField {
                Layout.fillWidth: true
                path: installField.shown.shown
                editable: true
                mayBeMissing: true
                onCommitted: path => root.setInstallFolder(path)
                onCopied: root.message(qsTr("Copied"), null)

                SettingsButton {
                    visible: root.steam.installFolder !== ""
                    text: qsTr("Use ~/Games")
                    onClicked: root.setInstallFolder("")
                }
                SettingsButton {
                    text: qsTr("Change")
                    tip: qsTr("Choose the folder games installed from an installer go in")
                    onClicked: root.chooseInstallFolder()
                }
            }
            SettingsNote {
                Layout.fillWidth: true
                visible: text !== ""
                textFormat: Text.PlainText
                color: Theme.controls.problemsText
                text: root.installRefusal
            }
        }
    }
}
