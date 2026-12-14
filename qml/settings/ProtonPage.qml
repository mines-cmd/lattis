pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
SettingsPage {
    id: root

    readonly property string description: qsTr("What Windows games you add start with: how they run, the Proton version and where their prefixes go.")

    signal message(string text, var link)
    signal failed(string title, string error)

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

    SettingsSectionHeader { text: qsTr("Defaults for new games") }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Applies to games you add from now on; each game can still be changed in its Properties.")
    }
    SettingsCard {
        SettingsLabeledRow {
            label: qsTr("Run with")
            note: qsTr("Steam runs the game as a non-Steam shortcut. umu-launcher runs it from Lattis, with no Steam needed.")

            SegmentedToggle {
                accessibleName: qsTr("Run new Proton games with")
                choices: [{ id: "steam", text: qsTr("Steam") },
                          { id: "umu", text: qsTr("umu-launcher") }]
                current: root.steam.defaultRunWith
                onPicked: id => root.set("default_run_with", id)
            }
        }

        SettingsField {
            label: qsTr("Proton version")
            enabled: root.steam.found

            SettingsComboBox {
                Layout.fillWidth: true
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

        SettingsField {
            id: prefixField
            label: qsTr("Default prefixes folder")
            readonly property var shown: { void root.steam; return Library.prefixFolderState(root.steam.prefixFolder) }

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
                Layout.bottomMargin: Theme.layout.spacing / 2
                visible: root.steam.prefixFolder !== "" && prefixField.shown.there && root.movablePrefixes > 0
                label: qsTr("Existing games")
                note: root.movablePrefixes === 1 ? qsTr("1 game keeps its prefix outside this folder.")
                      : qsTr("%1 games keep their prefix outside this folder.").arg(root.movablePrefixes)

                SettingsButton {
                    text: qsTr("Move them here")
                    onClicked: root.openPrefixMove()
                }
            }
            SettingsNote {
                Layout.fillWidth: true
                text: qsTr("New games get their own folder in it. Games already in the library keep their prefix until you move them.")
            }
        }

        SettingsField {
            id: installField
            label: qsTr("Install folder")
            readonly property var shown: { void root.steam; return Library.installFolderFor("") }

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
            SettingsNote {
                Layout.fillWidth: true
                text: qsTr("A game installed from an installer gets its own folder in it, named after its title. Each install can still pick another one.")
            }
        }
    }
}
