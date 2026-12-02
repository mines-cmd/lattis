pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
SettingsPage {
    id: root

    readonly property string description: qsTr("Import the games installed in Steam, and choose what new ones start with in their launch options.")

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
        prefixRefusal = Library.setSteamValue("prefix_folder", path)
    }

    function choosePrefixFolder() {
        const path = Library.prefixFolderState(steam.prefixFolder).path
        prefixDialog.startFolder = path === "" ? "" : path.slice(0, path.lastIndexOf("/"))
        prefixDialog.active = true
    }

    function reveal(item) {
        if (item === "shortcuts")
            openPicker()
        else if (item === "signin")
            Qt.callLater(openSignIn)
        else if (item === "prefix")
            Qt.callLater(() => root.flickable.contentY = Math.max(0, Math.min(
                                   prefixField.mapToItem(root.flickable.contentItem, 0, 0).y - root.flickable.height / 2,
                                   root.flickable.contentHeight - root.flickable.height)))
        else if (item === "runwith")
            Qt.callLater(() => root.flickable.contentY = Math.max(0, Math.min(
                                   runWithHeader.y - root.flickable.height / 2,
                                   root.flickable.contentHeight - root.flickable.height)))
        else if (item === "whole")
            Qt.callLater(() => root.flickable.contentY = Math.max(0, Math.min(wholeHeader.y,
                                   root.flickable.contentHeight - root.flickable.height)))
        else if (item === "queue")
            Qt.callLater(() => root.flickable.contentY = Math.max(0, Math.min(queueHeader.y,
                                   root.flickable.contentHeight - root.flickable.height)))
    }

    function openPicker() {
        picker.active = true
        picker.item.openFresh()
    }

    function openSignIn() {
        signIn.active = true
        signIn.item.ask()
    }

    function setDefault(id, on) {
        const ids = steam.defaultPresets.filter(p => p !== id)
        if (on)
            ids.push(id)
        // In the presets' order, so the file doesn't depend on the clicks'.
        set("default_presets", steam.presets.map(p => p.id).filter(p => ids.includes(p)))
    }

    component Field: ColumnLayout {
        id: field
        property alias label: name.text
        property bool marked: false
        property string markerText: qsTr("found automatically")

        Layout.fillWidth: true
        Layout.topMargin: Theme.layout.spacing
        spacing: Theme.layout.spacing / 2

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            Label {
                id: name
                color: Theme.controls.labelColor
                font.pixelSize: Theme.controls.labelFontSize
            }
            Label {
                visible: field.marked
                Layout.fillWidth: true
                text: field.markerText
                color: Theme.settingsWindow.markerColor
                font.pixelSize: Theme.settingsWindow.markerFontSize
                elide: Text.ElideRight
            }
            Item {
                visible: !field.marked
                Layout.fillWidth: true
            }
        }
    }

    extras: [
        Loader {
            id: picker
            active: false
            sourceComponent: ShortcutPicker {}
        },
        Loader {
            id: signIn
            active: false
            sourceComponent: SteamSignInPopup {}
        },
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
            id: folderDialog
            onPicked: path => root.set("path", path)
        },
        LazyFolderDialog {
            id: prefixDialog
            title: qsTr("Choose the default prefixes folder")
            onPicked: path => root.setPrefixFolder(path)
        }
    ]

    SettingsSectionHeader { text: qsTr("Steam") }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Steam's installed games show up in the library by themselves, launch through Steam, "
                   + "and keep the play time Steam records.")
    }
    SettingsCard {
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing
            Label {
                Layout.fillWidth: true
                text: qsTr("Import Steam games")
                color: Theme.controls.labelColor
                font.pixelSize: Theme.controls.labelFontSize
            }
            SettingsSwitch {
                checked: root.steam.enabled
                onToggled: root.set("enabled", checked)
            }
        }
        SettingsNote {
            Layout.fillWidth: true
            text: root.steam.status
            color: root.steam.problem ? Theme.controls.problemsText : Theme.controls.descriptionColor
        }

        Field {
            label: qsTr("Folder")
            marked: root.steam.found && root.steam.path === ""
            enabled: root.steam.enabled

            PathField {
                Layout.fillWidth: true
                path: root.steam.found ? root.steam.root : root.steam.path
                onCopied: root.message(qsTr("Copied"), null)
                missingText: root.steam.enabled ? qsTr("Not found") : qsTr("Not looked for")
                missingColor: root.steam.problem ? Theme.controls.problemsText
                                                 : Theme.controls.descriptionColor

                SettingsButton {
                    visible: root.steam.path !== ""
                    text: qsTr("Find automatically")
                    tip: qsTr("Look in ~/.steam/steam, then the Flatpak's folder")
                    onClicked: root.set("path", "")
                }
                SettingsButton {
                    text: qsTr("Change")
                    tip: qsTr("Choose Steam's folder: the one with steamapps in it")
                    onClicked: folderDialog.active = true
                }
            }
        }

        Field {
            label: qsTr("Account")
            enabled: root.steam.found && root.steam.users.length > 0

            SteamAccountBox {
                Layout.fillWidth: true
                onFailed: message => root.errorText = message
            }
        }
        SettingsNote {
            Layout.fillWidth: true
            text: qsTr("Play time, launch options and custom art are per account.")
        }
    }

    SettingsSectionHeader {
        id: wholeHeader
        text: qsTr("Whole library")
    }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Also list the games you own and your Steam Family shares with you that aren't installed. "
                   + "They show as not installed, and Install hands the download to Steam.")
    }
    SteamWholeLibrary {
        enabled: root.steam.enabled
        onFailed: text => root.errorText = text
        onMessage: (text, link) => root.message(text, link)
        onSignInRequested: root.openSignIn()
    }

    SettingsSectionHeader { visible: FfmpegTool.ownCopy; text: qsTr("ffmpeg") }
    SettingsNote {
        visible: FfmpegTool.ownCopy
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Installed by Lattis, to play your Steam clips. Removing it frees the space; "
                   + "playing a clip offers to install it again.")
    }
    SettingsCard {
        visible: FfmpegTool.ownCopy

        PathField {
            Layout.fillWidth: true
            path: FfmpegTool.path
            onCopied: root.message(qsTr("Copied"), null)

            SettingsButton {
                text: qsTr("Remove")
                danger: true
                tip: qsTr("Delete the copy of ffmpeg Lattis installed")
                onClicked: {
                    FfmpegTool.remove()
                    root.errorText = FfmpegTool.state === "failed" ? FfmpegTool.error : ""
                }
            }
        }
    }

    SettingsSectionHeader { text: qsTr("Non-Steam games") }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Windows games Steam runs with Proton, as non-Steam shortcuts. They launch through "
                   + "Steam and keep the play time it records.")
    }
    SettingsCard {
        enabled: root.steam.found

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing
            Label {
                Layout.fillWidth: true
                text: !root.steam.found ? qsTr("Steam isn't found.")
                      : !root.steam.shortcutsOk ? qsTr("Steam's list of non-Steam games couldn't be read.")
                      : root.steam.shortcuts === 0 ? qsTr("Steam has no non-Steam games yet.")
                      : qsTr("Steam has %n non-Steam game(s), %1 in the library.", "", root.steam.shortcuts)
                            .arg(root.steam.shortcutsInLibrary)
                color: Theme.controls.labelColor
                font.pixelSize: Theme.controls.labelFontSize
                wrapMode: Text.WordWrap
            }
            SettingsButton {
                text: qsTr("Add existing shortcuts")
                enabled: root.steam.shortcuts > root.steam.shortcutsInLibrary
                tip: qsTr("Choose which of Steam's non-Steam games to bring into the library")
                onClicked: root.openPicker()
            }
        }

        Field {
            label: qsTr("Proton version for new games")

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

        Field {
            id: prefixField
            label: qsTr("Default prefixes folder")
            readonly property var shown: { void root.steam; return Library.prefixFolderState(root.steam.prefixFolder) }

            PathField {
                Layout.fillWidth: true
                path: prefixField.shown.path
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
    }

    SettingsSectionHeader { id: runWithHeader; text: qsTr("Proton games") }
    SettingsCard {
        SettingsLabeledRow {
            label: qsTr("Run new Proton games with")
            note: qsTr("Applies to games you add from now on; each game can still be changed on its Launch tab.")

            SegmentedToggle {
                accessibleName: qsTr("Run new Proton games with")
                choices: [{ id: "steam", text: qsTr("Steam") },
                          { id: "umu", text: qsTr("umu-launcher") }]
                current: root.steam.defaultRunWith
                onPicked: id => root.set("default_run_with", id)
            }
        }
    }

    // Steam overwrites its files when it exits, so edits made while it runs wait.
    SettingsSectionHeader {
        id: queueHeader
        visible: root.steam.queue.length > 0
        text: qsTr("Waiting for Steam")
    }
    SettingsNote {
        visible: root.steam.queue.length > 0
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Steam takes these only while it's closed, so they're applied when it next closes.")
    }
    SettingsCard {
        visible: root.steam.queue.length > 0
        Repeater {
            model: root.steam.queue
            ColumnLayout {
                id: queued
                required property var modelData
                required property int index
                Layout.fillWidth: true
                spacing: 2

                SettingsDivider {
                    outset: true
                    visible: queued.index > 0 && Theme.settingsWindow.rowDividers
                    Layout.bottomMargin: Theme.layout.spacing
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.layout.spacing
                    PlainLabel {
                        Layout.fillWidth: true
                        text: queued.modelData.title
                        color: Theme.controls.labelColor
                        font.pixelSize: Theme.controls.labelFontSize
                        font.weight: Theme.font.strongWeight
                        elide: Text.ElideRight
                    }
                    SettingsButton {
                        implicitHeight: Theme.controls.footerButtonHeight
                        text: (queued.modelData.adds ?? false) ? qsTr("Undo and remove the game") : qsTr("Undo")
                        enabled: !GameRunner.closingSteam
                        onClicked: root.errorText = Library.undoSteamEdits(queued.modelData.id)
                    }
                }
                Repeater {
                    model: queued.modelData.changes
                    RowLayout {
                        id: change
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: Theme.layout.spacing
                        SettingsNote {
                            Layout.alignment: Qt.AlignTop
                            text: change.modelData.name
                            textFormat: Text.PlainText
                            wrapMode: Text.NoWrap
                        }
                        Label {
                            Layout.fillWidth: true
                            text: qsTr("%1  →  %2")
                                .arg(change.modelData.from !== "" ? change.modelData.from : qsTr("none"))
                                .arg(change.modelData.to !== "" ? change.modelData.to : qsTr("none"))
                            color: Theme.controls.inputText
                            font.family: Theme.font.monoFamily
                            font.pixelSize: Theme.controls.descriptionFontSize
                            wrapMode: Text.WrapAnywhere
                        }
                    }
                }
            }
        }
        SettingsDivider {
            outset: true
            Layout.topMargin: Theme.layout.spacing / 2
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.layout.spacing / 2
            Layout.bottomMargin: -Theme.settingsWindow.rowPadding / 2
            spacing: Theme.layout.spacing
            SettingsNote {
                Layout.fillWidth: true
                // Asked again when the queue or the closing changes; Steam starting
                // and stopping isn't signalled otherwise.
                readonly property bool steamRunning: {
                    root.steam
                    GameRunner.closingSteam
                    return GameRunner.steamRunning()
                }
                text: (root.steam.queue.length === 1 ? qsTr("1 game waiting")
                      : qsTr("%1 games waiting").arg(root.steam.queue.length)) + "  ·  "
                      + (steamRunning ? qsTr("Steam is running") : qsTr("Steam is closed"))
            }
            SettingsButton {
                implicitHeight: Theme.controls.footerButtonHeight
                text: GameRunner.closingSteam ? qsTr("Closing Steam") : qsTr("Close Steam and apply")
                enabled: !GameRunner.closingSteam
                onClicked: root.errorText = GameRunner.closeSteamAndApply()
            }
        }
    }

    SettingsSectionHeader { text: qsTr("Default presets") }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("New Steam games start with these in their launch options. Games already in the "
                   + "library keep theirs, unless you apply one to all of them.")
    }
    SettingsCard {
        Repeater {
            model: root.steam.presets
            RowLayout {
                id: defaultRow
                required property var modelData
                Layout.fillWidth: true
                spacing: Theme.layout.spacing

                SettingsCheckBox {
                    text: defaultRow.modelData.name
                    checked: root.steam.defaultPresets.includes(defaultRow.modelData.id)
                    onToggled: root.setDefault(defaultRow.modelData.id, checked)
                }
                SettingsNote {
                    Layout.fillWidth: true
                    text: root.steam.games === 0 ? ""
                          : qsTr("on in %1 of %2 Steam games")
                                .arg(defaultRow.modelData.games).arg(root.steam.games)
                    wrapMode: Text.NoWrap
                    elide: Text.ElideRight
                }
                SettingsButton {
                    text: qsTr("Apply to all")
                    enabled: defaultRow.modelData.games < root.steam.games
                    tip: qsTr("Turn %1 on in every Steam game's launch options")
                            .arg(defaultRow.modelData.name)
                    onClicked: root.errorText = Library.setSteamPresetForAll(defaultRow.modelData.id, true)
                }
                SettingsButton {
                    text: qsTr("Remove from all")
                    danger: enabled
                    enabled: defaultRow.modelData.games > 0
                    tip: qsTr("Turn %1 off in every Steam game's launch options")
                            .arg(defaultRow.modelData.name)
                    onClicked: root.errorText = Library.setSteamPresetForAll(defaultRow.modelData.id, false)
                }
            }
        }
    }

    SettingsSectionHeader { text: qsTr("Presets") }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Each one is a check box in a Steam game's settings, and adds these to its launch options.")
    }
    SettingsCard {
        Repeater {
            model: root.steam.presets
            ColumnLayout {
                id: preset
                required property var modelData
                required property int index
                Layout.fillWidth: true
                Layout.topMargin: index > 0 ? Theme.layout.spacing : 0
                spacing: 2

                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.layout.spacing
                    PlainLabel {
                        text: preset.modelData.name
                        color: Theme.controls.labelColor
                        font.pixelSize: Theme.controls.labelFontSize
                        font.weight: Theme.font.strongWeight
                    }
                    SettingsNote {
                        text: preset.modelData.builtIn
                              ? qsTr("built in, [presets.%1]").arg(preset.modelData.id)
                              : qsTr("[presets.%1]").arg(preset.modelData.id)
                    }
                    Item { Layout.fillWidth: true }
                }
                Label {
                    Layout.fillWidth: true
                    text: preset.modelData.adds
                    color: Theme.controls.inputText
                    font.family: Theme.font.monoFamily
                    font.pixelSize: Theme.controls.descriptionFontSize
                    wrapMode: Text.WrapAnywhere
                }
                SettingsNote {
                    visible: preset.modelData.note !== ""
                    Layout.fillWidth: true
                    text: preset.modelData.note
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: Theme.settingsWindow.sectionSpacing
        spacing: Theme.layout.spacing
        SettingsNote {
            Layout.fillWidth: true
            text: qsTr("Add your own, or change a built-in one, as [presets.<id>] in settings.toml, "
                       + "with a name and any of env, wrapper and args.")
        }
        SettingsButton {
            text: qsTr("Open settings.toml")
            iconPath: Icons.openExternal
            onClicked: {
                const err = GameRunner.openFile(Actions.settingsFile())
                if (err !== "")
                    root.failed(qsTr("Couldn't open the file"), qsTr("Could not open — path: %1").arg(err))
            }
        }
    }
}
