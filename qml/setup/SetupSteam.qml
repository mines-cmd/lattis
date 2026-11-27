pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Effects

// See docs/code/qml.md.
ColumnLayout {
    id: root

    required property var guide

    readonly property var steam: Library.steam
    // Turning the import off resets what Steam's found row shows, which would flash "wasn't found" as it folds.
    property var held: ({})
    readonly property bool heldLooking: held.enabled && !held.found && !held.problem
    readonly property bool pending: Library.setupPending
    readonly property bool looking: steam.enabled && !steam.found && !steam.problem
    readonly property int notInLibrary: steam.shortcuts - steam.shortcutsInLibrary
    readonly property var tools: steam.presets.filter(p => p.builtIn && (p.program === "" || p.programFound))

    spacing: Theme.onboarding.spacing

    Component.onCompleted: held = steam
    onSteamChanged: if (steam.enabled) held = steam

    function set(key, value) {
        const error = Library.setSteamValue(key, value)
        if (error !== "")
            guide.message(error)
    }

    function setDefault(id, on) {
        const ids = steam.defaultPresets.filter(p => p !== id)
        if (on)
            ids.push(id)
        set("default_presets", steam.presets.map(p => p.id).filter(p => ids.includes(p)))
    }

    SettingsCard {
        panel: true

        SetupCardHeader {
            icon: Icons.computer
            title: qsTr("Installed on this computer")
            tag: qsTr("No sign-in needed")
            subtitle: qsTr("Games Steam has downloaded here.")
        }
        SetupFold {
            open: root.steam.enabled
            gap: Theme.layout.spacing
            SetupDivider { visible: Theme.settingsWindow.rowDividers && root.held.enabled }

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.layout.spacing * 1.5

                SetupFoundMark { found: root.held.found }
                SetupRow {
                    label: root.heldLooking ? qsTr("Looking for Steam…")
                           : root.held.found ? qsTr("Steam found") : qsTr("Steam wasn't found")
                    note: root.heldLooking ? ""
                          : !root.held.found ? (root.held.path !== "" ? qsTr("There's no Steam in %1.").arg(root.held.path)
                                                 : qsTr("Not in ~/.steam/steam or the Flatpak's folder."))
                          : root.held.problem ? root.held.status
                          : (root.held.flatpak ? qsTr("%1 · Flatpak") : qsTr("%1 · native")).arg(root.held.shownRoot)
                    noteColor: root.held.problem ? Theme.controls.problemsText : Theme.controls.descriptionColor

                    SettingsNote {
                        visible: account.visible
                        text: qsTr("Account")
                    }
                    SteamAccountBox {
                        id: account
                        visible: root.held.found && root.held.users.length > 1
                        Layout.preferredWidth: Theme.settingsWindow.pickerWidth / 3
                        onFailed: message => root.guide.message(message)
                    }
                    Label {
                        visible: root.held.found && root.held.users.length === 1
                        text: root.held.users[0]?.name ?? ""
                        color: Theme.controls.labelColor
                        font.pixelSize: Theme.controls.labelFontSize
                        font.weight: Theme.font.strongWeight
                    }
                    SettingsButton {
                        visible: !root.held.found && !root.heldLooking && root.held.path !== ""
                        text: qsTr("Find automatically")
                        tip: qsTr("Look in ~/.steam/steam, then the Flatpak's folder")
                        onClicked: root.set("path", "")
                    }
                    SettingsButton {
                        visible: !root.held.found && !root.heldLooking
                        text: qsTr("Choose folder")
                        tip: qsTr("Choose Steam's folder: the one with steamapps in it")
                        onClicked: folderDialog.active = true
                    }
                }
            }
            SetupDivider { visible: Theme.settingsWindow.rowDividers && root.held.enabled }
        }

        SetupRow {
            label: qsTr("Import installed games")
            note: !root.held.enabled ? qsTr("Off: installed Steam games won't be imported.")
                  : !root.held.found ? ""
                  : root.held.installed === 0 ? qsTr("No installed games.")
                  : root.pending ? (root.held.installed === 1 ? qsTr("1 installed game will be added when you finish.")
                                    : qsTr("%1 installed games will be added when you finish.").arg(root.held.installed))
                  : root.held.installed === 1 ? qsTr("1 installed game.")
                  : qsTr("%1 installed games.").arg(root.held.installed)

            SettingsSwitch {
                checked: root.held.enabled
                onToggled: root.set("enabled", checked)
            }
        }

        SetupFold {
            open: root.steam.found
            gap: Theme.layout.spacing
            SetupDivider { visible: Theme.settingsWindow.rowDividers && root.steam.found }
            SetupRow {
                label: qsTr("Non-Steam games")
                note: !root.steam.shortcutsOk ? qsTr("Steam's list of non-Steam games couldn't be read.")
                      : root.steam.shortcuts === 0 ? qsTr("Steam has no non-Steam games.")
                      : root.notInLibrary === 0 ? qsTr("Every non-Steam game in Steam is in the library.")
                      : root.pending && root.guide.shortcutsToAdd.length > 0
                        ? qsTr("%1 of %2 will be added when you finish.").arg(root.guide.shortcutsToAdd.length)
                              .arg(root.notInLibrary)
                      : root.notInLibrary === 1 ? qsTr("1 shortcut in Steam isn't in the library yet.")
                      : qsTr("%1 shortcuts in Steam aren't in the library yet.").arg(root.notInLibrary)

                SettingsButton {
                    text: qsTr("Add existing shortcuts")
                    enabled: root.notInLibrary > 0
                    tip: qsTr("Choose which of Steam's non-Steam games to bring into the library")
                    onClicked: {
                        picker.active = true
                        picker.item.openFresh(root.pending && root.guide.shortcutsToAdd.length > 0
                                              ? root.guide.shortcutsToAdd : undefined)
                    }
                }
            }
        }
    }

    SetupFold {
        open: root.steam.found && root.steam.enabled
        gap: Theme.onboarding.spacing
        SettingsCard {
            panel: true

            SetupCardHeader {
                icon: Icons.steamLine
                title: qsTr("Your whole library")
                tag: qsTr("optional")
                subtitle: qsTr("Every game your account owns, installed or not.")
            }
            SetupDivider { visible: Theme.settingsWindow.rowDividers }
            SetupRow {
                label: SteamLibrary.authState === "signed_in" ? qsTr("Signed in as %1").arg(SteamLibrary.accountName)
                       : qsTr("Sign in with a QR code")
                note: SteamLibrary.authState === "signed_in"
                      ? qsTr("They're added to the library as not installed when you finish. Settings → Steam has the rest.")
                      : qsTr("Not available for now: Steam can flag a new sign-in as suspicious. Use a Web API key below.")

                SettingsButton {
                    visible: SteamLibrary.authState !== "signed_in"
                    enabled: false
                    text: qsTr("Sign in with Steam")
                    onClicked: {
                        signIn.active = true
                        signIn.item.ask()
                    }
                }
                SettingsButton {
                    visible: SteamLibrary.authState === "signed_in"
                    text: qsTr("Sign out")
                    danger: true
                    onClicked: SteamLibrary.signOut()
                }
            }
            SetupDivider { visible: Theme.settingsWindow.rowDividers }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.layout.spacing

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Web API key")
                    color: Theme.controls.labelColor
                    font.pixelSize: Theme.controls.labelFontSize
                }
                KeyRow {
                    secret: true
                    buttonWidth: showMetric.implicitWidth
                    Component.onCompleted: field.text = SteamLibrary.webKey
                    onFinished: {
                        if (field.text.trim() === SteamLibrary.webKey)
                            return
                        const error = SteamLibrary.setWebKey(field.text)
                        if (error !== "")
                            root.guide.message(error)
                    }
                }
                SettingsButton { id: showMetric; visible: false; text: qsTr("Show") }
                SettingsNote {
                    Layout.fillWidth: true
                    linkColor: Theme.gameEditor.linkColor
                    text: qsTr("Fetches the games you own, not the family's, without signing in. Your Game details "
                               + "must be public. <a href=\"%1\">Get a key</a>").arg(SteamLibrary.keyUrl())
                    onLinkActivated: link => GameRunner.openUrl(link)
                }
            }
        }
    }

    SetupFold {
        open: root.steam.found && root.tools.length > 0
        gap: Theme.onboarding.spacing
        SettingsCard {
            panel: true

            SetupRow {
                label: qsTr("Start new Steam games with")
                note: qsTr("Added to a game's launch options when it's first imported. Only tools found on this "
                           + "computer are listed.")
            }
            Repeater {
                model: root.tools
                RowLayout {
                    id: presetRow
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: Theme.layout.spacing

                    SettingsCheckBox {
                        text: presetRow.modelData.name
                        checked: root.steam.defaultPresets.includes(presetRow.modelData.id)
                        onToggled: root.setDefault(presetRow.modelData.id, checked)
                    }
                    SettingsNote {
                        Layout.fillWidth: true
                        text: presetRow.modelData.note
                    }
                }
            }
        }
    }

    SettingsNote {
        visible: root.pending && (root.steam.found || !root.steam.enabled)
        Layout.fillWidth: true
        text: qsTr("Nothing is imported until you finish, so your games come in with the info from "
                   + "“Game info”.")
    }
    // The dialogs' loaders live here, not among the page's children: an empty Loader in the layout
    // still gets a spacing gap, which showed as extra room above the first card.
    Item {
        Layout.fillWidth: true
        Layout.fillHeight: true

        Loader {
            id: picker
            active: false
            sourceComponent: ShortcutPicker {
                addNow: !root.pending
                onChosen: appIds => root.guide.shortcutsToAdd = appIds
            }
        }
        Loader {
            id: signIn
            active: false
            sourceComponent: SteamSignInPopup { scrim: true }
        }
        Loader {
            id: folderDialog
            active: false
            sourceComponent: RomFolderDialog {
                onPicked: path => root.set("path", path)
                onClosed: folderDialog.active = false
            }
        }
    }
}
