pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "../components/Args.js" as Args

// A tab of GameEditor; the editor keeps the state and reads these controls.
ColumnLayout {
    id: root

    required property var editor
    property alias platformBox: platformBox
    property alias emulatorBox: emulatorBox
    property alias argsField: argsField
    property alias protonBox: protonBox
    property alias runWithField: runWithField
    property alias prefixField: prefixField
    property alias wineBox: wineBox
    property alias launchOptionsField: launchOptionsField
    property alias makeExecutableBox: makeExecutableBox

    // The typed source stands in for the saved one only while the editor is open.
    function forgetUpdates() {
        if (updatesCard.item)
            Installer.forgetGameSource(editor.game.id)
    }

    // Commits what is typed in the path boxes; false when one of them can't be used.
    function keepPaths() {
        const files = editor.programGame && !editor.flatpakGame
        const used = [[romField, editor.romGame], [installField, !editor.romGame && !editor.flatpakGame],
                      [exeField, files], [startField, files && editor.startDirShown !== ""],
                      [prefixField, editor.prefixShown]]
        return used.every(([field, shown]) => !shown || field.keep())
    }
    function revertPaths() {
        for (const field of [romField, installField, exeField, startField])
            field.revert()
    }

    Layout.fillWidth: true
    Layout.fillHeight: false // as tall as its cards; layouts fill by default
    Layout.alignment: Qt.AlignTop
    spacing: Theme.gameEditor.cardSpacing

    EditorCard {
        title: qsTr("Install")

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.gameEditor.columnSpacing

            EditorField {
                Layout.fillWidth: false
                Layout.preferredWidth: platformBox.visible ? Theme.gameEditor.platformFieldWidth : -1
                Layout.alignment: Qt.AlignTop
                label: qsTr("Platform")

                RowLayout {
                    visible: !platformBox.visible
                    Layout.fillWidth: true
                    Layout.minimumHeight: Theme.controls.inputHeight
                    spacing: Theme.layout.spacing

                    Icon {
                        path: Icons.forPlatform(root.editor.adding ? (root.editor.platformChoices[platformBox.currentIndex]?.icon ?? "")
                                                                 : (root.editor.game.platformIcon ?? ""))
                        size: Theme.controls.iconSize
                        color: Theme.controls.inputText
                    }
                    Label {
                        Layout.fillWidth: true
                        text: root.editor.adding ? (root.editor.platformChoices[platformBox.currentIndex]?.name ?? "")
                                               : (root.editor.game.platformName ?? "")
                        color: Theme.controls.inputText
                        font.pixelSize: Theme.gameEditor.platformFontSize
                        elide: Text.ElideRight
                    }
                }
                SettingsComboBox {
                    id: platformBox
                    visible: root.editor.adding && root.editor.pick.platforms.length !== 1
                    Layout.fillWidth: true
                    model: root.editor.platformChoices.map(c => c.name)
                    displayText: currentIndex < 0 ? qsTr("Choose a platform") : currentText
                    onActivated: {
                        root.editor.errorLabel.text = ""
                        emulatorBox.currentIndex = 0
                    }
                }
            }

            EditorField {
                visible: root.editor.romGame
                Layout.alignment: Qt.AlignTop
                label: qsTr("ROM")

                PathField {
                    id: romField
                    onCopied: root.editor.message(qsTr("Copied"))
                    Layout.fillWidth: true
                    Layout.minimumHeight: Theme.controls.inputHeight
                    path: root.editor.romShown
                    missingText: qsTr("ROM not found")
                    missingColor: Theme.gameEditor.warningColor
                    fontSize: Theme.gameEditor.pathFontSize
                    editable: !root.editor.adding && ((root.editor.game.romKey ?? false) || root.editor.locating)
                    kind: "file"
                    // A URL, as the file dialog gives it.
                    onCommitted: path => root.editor.newRom = "file://" + path.split("/").map(encodeURIComponent).join("/")

                    SettingsButton {
                        visible: romField.editable
                        text: root.editor.locating ? qsTr("Locate") : qsTr("Change")
                        onClicked: root.editor.romPickerLoader.active = true
                    }
                }
            }

            EditorField {
                visible: root.editor.flatpakGame
                Layout.alignment: Qt.AlignTop
                label: qsTr("App id")
                help: qsTr("The Flatpak app Lattis runs, with the launch options below. Your system installs and "
                           + "updates it.")

                PathField {
                    onCopied: root.editor.message(qsTr("Copied"))
                    copyTip: qsTr("Copy the app id")
                    Layout.fillWidth: true
                    Layout.minimumHeight: Theme.controls.inputHeight
                    path: root.editor.flatpakId
                    fontSize: Theme.gameEditor.pathFontSize

                    SettingsButton {
                        visible: !root.editor.adding && (root.editor.game.installed ?? false)
                        iconPath: Icons.folder
                        tip: qsTr("Open the app's data folder")
                        onClicked: root.editor.openFolder()
                    }
                }
                EditorHint {
                    open: !root.editor.adding && root.editor.flatpakGame && !(root.editor.game.installed ?? true)
                    color: Theme.gameEditor.warningColor
                    text: qsTr("Not installed: installing the app again brings the game back, with the same play time.")
                }
                EditorHint {
                    open: !root.editor.adding && root.editor.game.flatpakScope === "system"
                    text: qsTr("Installed for the whole system: to uninstall it, remove it in your software center.")
                }
            }

            EditorField {
                visible: !root.editor.romGame && !root.editor.flatpakGame
                Layout.alignment: Qt.AlignTop
                label: qsTr("Install location")
                help: root.editor.programGame
                      ? qsTr("The game's whole folder, with the program somewhere inside. Open folder "
                             + "opens it, and the game's size is this folder's.")
                      : root.editor.heroicGame ? qsTr("Where Heroic installed the game.")
                      : qsTr("Where Steam installed the game.")

                PathField {
                    id: installField
                    onCopied: root.editor.message(qsTr("Copied"))
                    Layout.fillWidth: true
                    Layout.minimumHeight: Theme.controls.inputHeight
                    path: root.editor.newInstallDir !== "" ? root.editor.newInstallDir : (root.editor.game.installPath ?? "")
                    missingText: root.editor.programGame ? qsTr("Not set") : qsTr("Not installed")
                    missingColor: Theme.gameEditor.hintColor
                    fontSize: Theme.gameEditor.pathFontSize
                    editable: root.editor.programGame
                    onCommitted: path => root.editor.newInstallDir = path

                    SettingsButton {
                        visible: !root.editor.adding && installField.path !== "" && root.editor.newInstallDir === ""
                        iconPath: Icons.folder
                        tip: qsTr("Open the install folder")
                        onClicked: root.editor.openFolder()
                    }
                    SettingsButton {
                        visible: root.editor.programGame
                        iconPath: Icons.editLine
                        tip: qsTr("Change the install folder")
                        onClicked: root.editor.folderPickerLoader.pickFor("install")
                    }
                    SettingsButton {
                        id: verifyButton
                        // The game's job, read again whenever Legendary's jobs change.
                        readonly property var job: { void GameRunner.legendary.jobs; return GameRunner.epicJob(root.editor.game.id ?? "") }
                        readonly property bool working: (job.kind ?? "") !== "" && job.state !== "failed"
                        visible: root.editor.heroicGame && (root.editor.game.installed ?? false) && GameRunner.legendaryFound()
                        text: working ? (job.kind === "repair" ? qsTr("Verifying") : qsTr("Updating")) : qsTr("Verify files")
                        enabled: !working
                        tip: qsTr("Check every file against Epic's and download the ones that are broken or missing")
                        onClicked: root.editor.errorLabel.text = GameRunner.verifyEpic(root.editor.game.id)
                    }
                    SettingsButton {
                        visible: root.editor.heroicGame
                        text: qsTr("Open Heroic")
                        tip: qsTr("This game's other settings and its updates are in Heroic")
                        onClicked: root.editor.errorLabel.text = GameRunner.openHeroic()
                    }
                }
            }
        }

        EditorField {
            visible: root.editor.programGame && !root.editor.flatpakGame
            label: qsTr("Program")
            help: root.editor.linuxGame
                  ? qsTr("The program or script the launcher runs, with the launch options below. "
                         + "It counts as running until every process it started has ended.")
                  : root.editor.umuGame
                  ? qsTr("The .exe umu-launcher runs with Proton, with the launch options below.")
                  : qsTr("The .exe Steam runs, the target of the game's shortcut in Steam. Changing it "
                         + "here changes the shortcut, and the other way around.")

            PathField {
                id: exeField
                editable: !root.editor.adding
                kind: "file"
                onCommitted: path => root.editor.newExe = path
                onCopied: root.editor.message(qsTr("Copied"))
                Layout.fillWidth: true
                Layout.minimumHeight: Theme.controls.inputHeight
                path: root.editor.exeShown
                missingText: qsTr("Not set")
                missingColor: Theme.gameEditor.warningColor
                fontSize: Theme.gameEditor.pathFontSize

                SettingsButton {
                    visible: !root.editor.adding
                    readonly property bool locating: root.editor.newExe === ""
                        && ((root.editor.game.gameNotFound ?? false) || (root.editor.game.uninstalled ?? false))
                    text: locating ? qsTr("Locate") : ""
                    iconPath: locating ? "" : Icons.editLine
                    tip: locating ? "" : qsTr("Change the program")
                    onClicked: root.editor.exePickerLoader.active = true
                }
            }
            EditorHint {
                open: root.editor.newExe === "" && (root.editor.game.gameNotFound ?? false)
                color: Theme.gameEditor.warningColor
                text: root.editor.linuxGame
                      ? qsTr("Game not found: there's no program there, or it isn't executable. "
                             + "Locate it if the game moved; picking it makes it executable.")
                      : root.editor.umuGame
                      ? qsTr("Game not found: there's no program there, so umu-launcher can't start it. "
                             + "Locate it if the game moved.")
                      : qsTr("Game not found: there's no program there, so Steam can't start it. "
                             + "Locate it if the game moved.")
            }
            EditorHint {
                open: root.editor.newExe === "" && (root.editor.game.uninstalled ?? false)
                text: root.editor.linuxGame
                      ? qsTr("Uninstalled: its files were deleted. Locating the program brings it "
                             + "back, with the same play time.")
                      : root.editor.umuGame
                      ? qsTr("Uninstalled: its files were deleted. Locating the program brings it "
                             + "back, with the same prefix and play time.")
                      : qsTr("Uninstalled: it has no shortcut in Steam. Locating the program adds one "
                             + "again, with the same prefix and play time.")
            }
            SettingsCheckBox {
                id: makeExecutableBox
                visible: root.editor.addingLinux && !(root.editor.pick.executable ?? true)
                text: qsTr("Make it executable")
                ToolTip.visible: hovered
                ToolTip.delay: Theme.tooltip.delay
                ToolTip.text: qsTr("It isn't marked as a program yet (chmod +x); without that, "
                                   + "it can't be launched")
            }
            EditorTextAction {
                visible: root.editor.startDirShown === ""
                text: qsTr("Start in another folder")
                iconPath: Icons.folder
                tip: root.editor.linuxGame || root.editor.umuGame ? qsTr("The folder the program starts in: by default, its own")
                                         : qsTr("Steam's \"Start in\": by default, the program's own folder")
                onClicked: root.editor.folderPickerLoader.pickFor("start")
            }
        }
        EditorField {
            visible: root.editor.programGame && !root.editor.flatpakGame && root.editor.startDirShown !== ""
            label: qsTr("Start in")

            PathField {
                id: startField
                editable: true
                onCommitted: path => {
                    root.editor.newStartDir = path
                    root.editor.startDirCleared = false
                }
                onCopied: root.editor.message(qsTr("Copied"))
                Layout.fillWidth: true
                Layout.minimumHeight: Theme.controls.inputHeight
                path: root.editor.startDirShown
                fontSize: Theme.gameEditor.pathFontSize

                SettingsButton {
                    iconPath: Icons.editLine
                    tip: qsTr("Change the start folder")
                    onClicked: root.editor.folderPickerLoader.pickFor("start")
                }
                SettingsButton {
                    iconPath: Icons.close
                    tip: qsTr("Start in the program's own folder")
                    onClicked: {
                        root.editor.newStartDir = ""
                        root.editor.startDirCleared = true
                    }
                }
            }
        }
        EditorHint {
            open: root.editor.adding && root.editor.pick.platforms.length === 0
            text: qsTr("None of your platforms' emulators run %1 files. They take:")
                      .arg(root.editor.pick.fileName?.includes(".") ? "." + root.editor.pick.fileName.split(".").pop()
                                                                    : root.editor.pick.fileName ?? "")
                  + root.editor.platformChoices.map(c => "\n" + c.name + ": " + c.takes).join("")
        }
        EditorHint {
            open: root.editor.newRomOwner !== null
            text: qsTr("This file is also %1 in your library. Saving merges it into this game: its play "
                       + "time, favorite, tags and missing art come over, and it's removed.")
                      .arg(root.editor.newRomOwner?.title ?? "")
        }
    }

    EditorCard {
        title: qsTr("Run")
        visible: root.editor.romGame

        EditorField {
            label: qsTr("Emulator")

            SettingsComboBox {
                id: emulatorBox
                Layout.fillWidth: true
                model: [qsTr("Platform default (%1)").arg(root.editor.emulators.defaultEmulator || qsTr("none"))]
                       .concat(root.editor.emulators.choices.map(c => c.installed ? c.name
                                                                                : qsTr("%1 (not installed)").arg(c.name)))
            }
            EditorHint {
                readonly property string before: root.editor.emulators.choices.find(c => c.id === root.editor.game.emulator)?.name
                                                 ?? root.editor.emulators.defaultEmulator
                readonly property string after: root.editor.emulator?.name ?? root.editor.emulators.defaultEmulator
                open: (root.editor.game.playMinutes ?? 0) > 0 && before !== after
                color: Theme.gameEditor.warningColor
                text: qsTr("Saves stay in each emulator's own folders; your progress in %1 won't be in %2.")
                          .arg(before).arg(after)
            }
        }

        EditorField {
            label: qsTr("Launch arguments")

            SettingsTextField {
                id: argsField
                Layout.fillWidth: true
                placeholderText: qsTr("None")
                onAccepted: root.editor.save()
            }
            EditorHint {
                readonly property var shown: root.editor.emulator ?? root.editor.emulators.choices.find(
                                                 c => c.name === root.editor.emulators.defaultEmulator) ?? null
                open: shown !== null
                text: shown === null ? ""
                    : shown.args.length > 0 ? qsTr("Added after %1's own: %2").arg(shown.name).arg(Args.join(shown.args))
                    : qsTr("%1 has no arguments of its own").arg(shown.name)
            }
        }
    }

    EditorCard {
        title: qsTr("Run")
        visible: !root.editor.romGame && (!root.editor.heroicGame || root.editor.heroicInfo.settings !== undefined
                                          || (root.editor.heroicInfo.error ?? "") !== "")

        EditorHint {
            open: (root.editor.heroicInfo.error ?? "") !== ""
            color: Theme.gameEditor.warningColor
            text: qsTr("Heroic's settings for this game can't be read: %1").arg(root.editor.heroicInfo.error ?? "")
        }

        EditorField {
            visible: root.editor.heroicGame && root.editor.heroicInfo.settings !== undefined
            label: qsTr("Wine version")
            help: qsTr("The Proton or Wine build Heroic runs the game with, as in its game settings. "
                       + "Heroic's own builds, Steam's compatibility tools and the system's Wine are listed.")

            SettingsComboBox {
                id: wineBox
                Layout.fillWidth: true
                model: (root.editor.heroicInfo.wines ?? []).map(w => w.label)
                onActivated: root.editor.setHeroic("wine", root.editor.heroicInfo.wines[currentIndex].wine)
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: root.editor.protonGame || root.editor.onSteam || root.editor.umuGame
            spacing: Theme.gameEditor.columnSpacing

            RunWithField {
                id: runWithField
                visible: root.editor.protonGame
                Layout.fillWidth: false
                Layout.alignment: Qt.AlignTop
                current: root.editor.runWith
                steamAvailable: root.editor.umuInfo.steamFound
                onPicked: id => root.editor.setRunWith(id)
            }

            EditorField {
                id: protonVersionField
                visible: root.editor.onSteam || root.editor.umuGame
                Layout.alignment: Qt.AlignTop
                label: qsTr("Proton version")
                help: root.editor.umuGame
                      ? qsTr("The Proton umu-launcher runs the program with. “umu's Proton (latest)” is downloaded by "
                             + "umu itself and kept up to date.")
                      : root.editor.protonGame
                      ? qsTr("The compatibility tool Steam runs the program with, as in its Properties. "
                             + "None for a Linux program.")
                      : qsTr("The compatibility tool that runs the game, as in Steam's Properties.")

                SettingsComboBox {
                    id: protonBox
                    Layout.fillWidth: true
                    model: root.editor.protonChoices.map(c => c.displayName)
                }
            }
        }

        EditorHint {
            open: !root.editor.umuInfo.steamFound && root.editor.protonGame
            text: qsTr("Steam isn't installed, so umu-launcher is the only choice.")
        }
        EditorHint {
            open: root.editor.umuGame && root.editor.umuInfo.missing !== ""
            color: Theme.gameEditor.warningColor
            text: root.editor.umuInfo.missing
        }

        Unfold {
            open: root.editor.prefixShown
            visible: open || progress > 0
            Layout.fillWidth: true

            PrefixField {
                id: prefixField
                editor: root.editor
                proton: root.editor.prefixProton
                launchOptions: launchOptionsField.text
            }
        }

        EditorField {
            id: presetsField
            readonly property bool epic: root.editor.heroicGame
            readonly property var presets: epic ? (root.editor.heroicInfo.presets ?? []) : (root.editor.game.steamPresets ?? [])
            visible: presets.length > 0 && (!epic || root.editor.heroicInfo.settings !== undefined)
            label: qsTr("Presets")

            Flow {
                Layout.fillWidth: true
                spacing: Theme.gameEditor.presetSpacing

                Repeater {
                    model: presetsField.presets

                    SettingsCheckBox {
                        id: presetBox
                        required property var modelData
                        function isOn() {
                            return root.editor.heroicGame ? Library.heroicPresetOn(root.editor.heroicDraft, modelData.id)
                                                          : Library.steamPresetOn(launchOptionsField.text, modelData.id)
                        }
                        text: modelData.name
                        checked: isOn()
                        ToolTip.visible: hovered
                        ToolTip.delay: Theme.tooltip.delay
                        ToolTip.text: qsTr("Adds %1").arg(modelData.adds)
                        onToggled: {
                            if (root.editor.heroicGame)
                                root.editor.heroicDraft = Library.setHeroicPreset(root.editor.heroicDraft, modelData.id, checked)
                            else
                                launchOptionsField.text = Library.setSteamPreset(launchOptionsField.text,
                                                                                 modelData.id, checked)
                            // Clicking broke the binding; the text says what's on.
                            checked = Qt.binding(() => presetBox.isOn())
                        }
                    }
                }
            }
        }

        EditorField {
            visible: root.editor.heroicGame && root.editor.heroicInfo.settings !== undefined
            label: qsTr("Launch options")

            SettingsTextField {
                Layout.fillWidth: true
                placeholderText: qsTr("None")
                text: root.editor.heroicDraft.launcherArgs ?? ""
                onTextEdited: root.editor.setHeroic("launcherArgs", text)
                onAccepted: root.editor.save()
            }
            EditorHint {
                text: qsTr("The arguments Heroic starts the game with, e.g. -windowed. MangoHud and GameMode "
                           + "are Heroic's own switches; other presets fill its variables and wrappers.")
            }
        }

        EditorField {
            visible: !root.editor.heroicGame
            label: qsTr("Launch options")

            SettingsTextField {
                id: launchOptionsField
                Layout.fillWidth: true
                placeholderText: qsTr("None")
                onAccepted: root.editor.save()
            }
            EditorHint {
                text: root.editor.flatpakGame
                      ? qsTr("Written like Steam's: variables reach the app, arguments go after %command%, "
                             + "and a wrapper before it runs outside the app's sandbox.")
                      : root.editor.linuxGame
                      ? qsTr("Written like Steam's: variables, then a wrapper before %command%, "
                             + "arguments after it, e.g. mangohud %command% --fullscreen")
                      : qsTr("Same as Steam's launch options, e.g. mangohud %command%")
            }
        }

        Unfold {
            open: root.editor.heroicGame ? root.editor.heroicPending || (root.editor.heroicEdited && root.editor.heroicRunning)
                                        : root.editor.onSteam && (root.editor.adding ? root.editor.steamRunning
                                                                                     : root.editor.steamPending || (root.editor.steamEdited && root.editor.steamRunning))
            visible: open || progress > 0
            Layout.fillWidth: true

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.layout.spacing

                Label {
                    Layout.fillWidth: true
                    text: root.editor.heroicGame ? (root.editor.heroicEdited ? qsTr("Heroic is running: saving applies this when it closes")
                                                                    : qsTr("Waiting for Heroic to close to apply this"))
                        : root.editor.adding ? qsTr("Steam is running: the game is added to it when it closes")
                        : root.editor.steamEdited ? qsTr("Steam is running: saving applies this when it closes")
                        : root.editor.shortcutQueued ? qsTr("Waiting for Steam to close to add this game to it")
                        : qsTr("Waiting for Steam to close to apply this")
                    color: Theme.gameEditor.pendingColor
                    font.pixelSize: Theme.gameEditor.hintFontSize
                    wrapMode: Text.WordWrap
                }
                SettingsButton {
                    focusPolicy: Qt.TabFocus
                    visible: !root.editor.heroicGame
                    text: GameRunner.closingSteam ? qsTr("Closing Steam") : qsTr("Close Steam and apply")
                    enabled: !GameRunner.closingSteam
                    tip: qsTr("Saves, closes Steam, writes the changes and starts Steam again")
                    onClicked: root.editor.closeSteamAndApply()
                }
                SettingsButton {
                    focusPolicy: Qt.TabFocus
                    visible: root.editor.heroicGame
                    text: GameRunner.closingHeroic ? qsTr("Closing Heroic") : qsTr("Close Heroic and apply")
                    enabled: !GameRunner.closingHeroic
                    tip: qsTr("Saves, closes Heroic and writes the changes. Not while an Epic game runs.")
                    onClicked: root.editor.closeHeroicAndApply()
                }
            }
        }
    }

    Loader {
        id: updatesCard
        readonly property bool wanted: root.editor.appImageGame
        Layout.fillWidth: true
        onWantedChanged: sync()
        Component.onCompleted: sync()
        function sync() {
            if (wanted)
                setSource("EditorUpdatesCard.qml", { editor: root.editor })
            else
                source = ""
        }
    }
}
