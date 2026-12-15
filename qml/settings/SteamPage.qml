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

    function setFolder(path) {
        root.errorText = SettingUndo.save(qsTr("Steam folder"), "steam", "", "path", root.steam.path, path)
    }

    function set(key, value) {
        root.errorText = Library.setSteamValue(key, value)
    }

    function reveal(item) {
        if (item === "shortcuts")
            openPicker()
        else if (item === "signin")
            Qt.callLater(openSignIn)
        else if (item === "whole")
            Qt.callLater(() => root.flickable.contentY = Math.max(0, Math.min(wholeHeader.y,
                                   root.flickable.contentHeight - root.flickable.height)))
        else if (item === "presets")
            Qt.callLater(() => root.flickable.contentY = Math.max(0, root.flickable.contentHeight - root.flickable.height))
        else if (item === "preset_new")
            Qt.callLater(openPresetEditor, null)
        else if (item === "preset_edit")
            Qt.callLater(() => openPresetEditor(steam.presets[0]))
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

    function openPresetEditor(preset) {
        presetEditor.active = true
        if (preset)
            (presetEditor.item as SteamPresetDialog).openEdit(preset)
        else
            (presetEditor.item as SteamPresetDialog).openNew()
    }

    function openPresetGames(preset, anchor) {
        presetGames.active = true
        const popup = presetGames.item as SteamPresetGamesPopup
        if (popup.opened) {
            popup.close()
            return
        }
        popup.openFor(preset, steam.games, anchor)
    }

    function openPresetRemove(preset) {
        presetRemove.active = true
        (presetRemove.item as SteamPresetRemoveDialog).openFor(preset)
    }

    function setDefault(id, on) {
        const ids = steam.defaultPresets.filter(p => p !== id)
        if (on)
            ids.push(id)
        // In the presets' order, so the file doesn't depend on the clicks'.
        set("default_presets", steam.presets.map(p => p.id).filter(p => ids.includes(p)))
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
            id: presetEditor
            active: false
            sourceComponent: SteamPresetDialog {
                onSaved: text => root.message(text, null)
            }
        },
        Loader {
            id: presetGames
            active: false
            sourceComponent: SteamPresetGamesPopup {
                onTurnOffRequested: (id, ids) => root.errorText = ids.length === 0
                    ? Library.setSteamPresetForAll(id, false) : Library.setSteamPresetForGames(id, ids, false)
            }
        },
        Loader {
            id: presetRemove
            active: false
            sourceComponent: SteamPresetRemoveDialog {
                onRemoved: text => root.message(text, null)
                onFailed: error => root.errorText = error
            }
        },
        LazyFolderDialog {
            id: folderDialog
            onPicked: path => root.setFolder(path)
        }
    ]

    SettingsSectionHeader { text: qsTr("Installed games") }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("They launch through Steam and keep the play time it records.")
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
                    text: !root.steam.enabled ? qsTr("Off: Steam's games show as not installed.")
                          : root.steam.problem || !root.steam.found ? root.steam.status
                          : qsTr("%n found", "", root.steam.installed)
                    color: root.steam.enabled && (root.steam.problem || !root.steam.found)
                           ? Theme.controls.problemsText : Theme.controls.descriptionColor
                }
            }
            SettingsSwitch {
                checked: root.steam.enabled
                onToggled: root.set("enabled", checked)
            }
        }

        SettingsDivider {
            outset: true
            visible: Theme.settingsWindow.rowDividers
            Layout.topMargin: Math.max(0, Theme.settingsWindow.cardPadding + Theme.settingsWindow.rowPadding - Theme.layout.spacing)
        }

        SettingsField {
            Layout.topMargin: Math.max(0, Theme.settingsWindow.cardPadding + Theme.settingsWindow.rowPadding - Theme.layout.spacing)
            label: qsTr("Steam folder")
            marked: root.steam.found && root.steam.path === ""
            enabled: root.steam.enabled

            PathField {
                Layout.fillWidth: true
                path: root.steam.found ? root.steam.root : root.steam.path
                editable: true
                onCommitted: path => root.setFolder(path)
                onCopied: root.message(qsTr("Copied"), null)
                missingText: root.steam.enabled ? qsTr("Not found") : qsTr("Not looked for")
                missingColor: root.steam.problem ? Theme.controls.problemsText
                                                 : Theme.controls.descriptionColor

                SettingsButton {
                    visible: root.steam.path !== ""
                    text: qsTr("Find automatically")
                    tip: qsTr("Look in ~/.steam/steam, then the Flatpak's folder")
                    onClicked: root.setFolder("")
                }
                SettingsButton {
                    text: qsTr("Change")
                    tip: qsTr("Choose Steam's folder: the one with steamapps in it")
                    onClicked: folderDialog.active = true
                }
            }
        }

        SettingsField {
            visible: root.steam.users.length > 1 || root.steam.user !== ""
            label: qsTr("Account")
            enabled: root.steam.found && root.steam.users.length > 0

            SteamAccountBox {
                Layout.fillWidth: true
                onFailed: message => root.errorText = message
            }
            SettingsNote {
                Layout.fillWidth: true
                text: qsTr("Play time, launch options and art are kept per account.")
            }
        }
    }

    SettingsSectionHeader {
        id: wholeHeader
        text: qsTr("Owned and Family games")
    }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Show the games you own, and the ones shared through Steam Family, even when they aren't installed. "
                   + "Install hands the download to Steam.")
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
        text: qsTr("Installed by Lattis to play your Steam clips. Removing it frees the space.")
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
        text: qsTr("Windows games set to run with Steam launch through it and keep its play time.")
    }
    SettingsCard {
        enabled: root.steam.found

        RowLayout {
            id: nonSteam
            readonly property int missing: root.steam.shortcuts - root.steam.shortcutsInLibrary

            Layout.fillWidth: true
            spacing: Theme.layout.spacing * 1.5
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Label {
                    Layout.fillWidth: true
                    text: !root.steam.found ? qsTr("Steam isn't found.")
                          : !root.steam.shortcutsOk ? qsTr("Steam's list of non-Steam games couldn't be read.")
                          : root.steam.shortcuts === 0 ? qsTr("None in Steam yet")
                          : qsTr("%n in Steam", "", root.steam.shortcuts)
                    color: Theme.controls.labelColor
                    font.pixelSize: Theme.controls.labelFontSize
                    wrapMode: Text.WordWrap
                }
                SettingsNote {
                    visible: root.steam.found && root.steam.shortcutsOk && root.steam.shortcuts > 0
                    Layout.fillWidth: true
                    text: nonSteam.missing <= 0 ? qsTr("All in the library")
                          : qsTr("%1 in the library").arg(root.steam.shortcutsInLibrary)
                }
            }
            SettingsButton {
                visible: nonSteam.missing > 0
                text: qsTr("Add existing shortcuts")
                tip: qsTr("Choose which of Steam's non-Steam games to bring into the library")
                onClicked: root.openPicker()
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
        text: qsTr("Applied when Steam next closes.")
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

    SettingsSectionHeader { text: qsTr("Launch presets") }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Ticked ones start on in new Steam games. Games already in the library keep their own.")
    }
    SettingsCard {
        Repeater {
            model: root.steam.presets
            ColumnLayout {
                id: preset
                required property var modelData
                required property int index
                readonly property real dividerGap: Math.max(0, Theme.settingsWindow.cardPadding
                                                             + Theme.settingsWindow.rowPadding - Theme.layout.spacing)

                Layout.fillWidth: true
                spacing: 2

                SettingsDivider {
                    outset: true
                    visible: preset.index > 0 && Theme.settingsWindow.rowDividers
                    Layout.topMargin: preset.dividerGap
                    Layout.bottomMargin: preset.dividerGap + Theme.layout.spacing - parent.spacing
                }

                RowLayout {
                    id: presetRow
                    Layout.fillWidth: true
                    spacing: Theme.layout.spacing

                    SettingsCheckBox {
                        text: preset.modelData.name
                        checked: root.steam.defaultPresets.includes(preset.modelData.id)
                        onToggled: root.setDefault(preset.modelData.id, checked)
                    }
                    Rectangle {
                        id: commandTag
                        readonly property string command: preset.modelData.adds.replace(/ %command%$/, "")

                        Layout.minimumWidth: 0
                        implicitWidth: commandText.implicitWidth + 2 * Theme.layout.spacing
                        implicitHeight: commandText.implicitHeight + Theme.layout.spacingSmall
                        radius: Theme.controls.inputRadius / 2
                        color: Theme.controls.inputBackground

                        Label {
                            id: commandText
                            anchors.fill: parent
                            anchors.leftMargin: Theme.layout.spacing
                            anchors.rightMargin: Theme.layout.spacing
                            verticalAlignment: Text.AlignVCenter
                            text: commandTag.command
                            textFormat: Text.PlainText
                            color: Theme.controls.descriptionColor
                            font.family: Theme.font.monoFamily
                            font.pixelSize: Theme.controls.descriptionFontSize
                            elide: Text.ElideRight
                        }
                        HoverHandler { id: commandHover }
                        ToolTip {
                            visible: commandText.truncated && commandHover.hovered
                            delay: Theme.tooltip.delay
                            text: preset.modelData.adds
                        }
                    }
                    Item { Layout.fillWidth: true }
                    SettingsNote {
                        visible: preset.modelData.games === 0
                        Layout.rightMargin: 2
                        text: qsTr("No games")
                        wrapMode: Text.NoWrap
                    }
                    SettingsButton {
                        id: countButton
                        visible: preset.modelData.games > 0
                        ghost: true
                        implicitHeight: Theme.controls.inputHeight - 8
                        iconPath: Icons.chevronDown
                        iconTrailing: true
                        iconSize: Theme.controls.descriptionFontSize
                        font.pixelSize: Theme.controls.descriptionFontSize
                        textColor: lit ? Theme.controls.labelColor : Theme.controls.descriptionColor
                        iconSpacing: Theme.layout.spacingSmall
                        rightPadding: 0
                        text: qsTr("%n game(s)", "", preset.modelData.games)
                        tip: qsTr("On in %1 of %2 Steam games").arg(preset.modelData.games).arg(root.steam.games)
                        onClicked: root.openPresetGames(preset.modelData, countButton)
                    }
                    ListButton {
                        id: moreButton
                        iconPath: Icons.more
                        tip: qsTr("More")
                        onClicked: {
                            // From the row, not the button: it is still shrunk by its press when the click lands.
                            const at = moreButton.parent.mapToItem(presetRow, moreButton.x + moreButton.width, moreButton.y + moreButton.height)
                            presetMenu.rightEdge = at.x
                            presetMenu.toggle(presetRow, at.x - presetMenu.width, at.y + 2)
                        }
                    }
                    SettingsMenu {
                        id: presetMenu
                        pops: true
                        popDirection: "below"
                        textColor: Theme.menu.rowMenuText
                        property real rightEdge
                        // Its entries are measured once it opens, so the width at the click can be short.
                        onWidthChanged: if (visible) x = rightEdge - width

                        SettingsMenuItem {
                            text: qsTr("Turn on in all %n game(s)", "", root.steam.games)
                            enabled: preset.modelData.games < root.steam.games
                            onTriggered: root.errorText = Library.setSteamPresetForAll(preset.modelData.id, true)
                        }
                        SettingsMenuItem {
                            text: qsTr("Turn off in all games")
                            enabled: preset.modelData.games > 0
                            onTriggered: root.errorText = Library.setSteamPresetForAll(preset.modelData.id, false)
                        }
                        SettingsMenuSeparator {}
                        SettingsMenuItem {
                            text: qsTr("Edit…")
                            onTriggered: root.openPresetEditor(preset.modelData)
                        }
                        SettingsMenuItem {
                            want: !preset.modelData.builtIn
                            danger: true
                            text: qsTr("Delete…")
                            onTriggered: root.openPresetRemove(preset.modelData)
                        }
                        SettingsMenuItem {
                            want: preset.modelData.builtIn && preset.modelData.changed
                            text: qsTr("Back to the built-in version")
                            onTriggered: root.openPresetRemove(preset.modelData)
                        }
                        SettingsMenuItem {
                            enabled: false
                            text: preset.modelData.builtIn ? qsTr("[presets.%1] · built in").arg(preset.modelData.id)
                                                           : qsTr("[presets.%1]").arg(preset.modelData.id)
                        }
                    }
                }
                SettingsNote {
                    visible: preset.modelData.note !== ""
                    Layout.fillWidth: true
                    Layout.leftMargin: Theme.controls.checkboxSize + Theme.layout.spacing
                    text: preset.modelData.note
                    textFormat: Text.PlainText
                }
            }
        }
        SettingsDivider {
            outset: true
            visible: Theme.settingsWindow.rowDividers
            Layout.topMargin: Math.max(0, Theme.settingsWindow.cardPadding + Theme.settingsWindow.rowPadding - Theme.layout.spacing)
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Math.max(0, Theme.settingsWindow.cardPadding + Theme.settingsWindow.rowPadding - Theme.layout.spacing)
            spacing: Theme.layout.spacing
            SettingsNote {
                Layout.fillWidth: true
                text: qsTr("Your own presets are kept in settings.toml.")
            }
            SettingsButton {
                text: qsTr("New preset")
                iconPath: Icons.add
                onClicked: root.openPresetEditor(null)
            }
        }
    }
}
