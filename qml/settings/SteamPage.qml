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
    signal showPresets()

    readonly property var steam: Library.steam
    readonly property real dividerGap: Math.max(0, Theme.settingsWindow.cardPadding
                                                 + Theme.settingsWindow.rowPadding - Theme.layout.spacing)

    function setFolder(path) {
        root.errorText = SettingUndo.save(qsTr("Steam folder"), "steam", "", "path", root.steam.path, path)
    }

    function set(key, value) {
        root.errorText = Library.setSteamValue(key, value)
    }

    // Both switches change what the next poll shows, so it runs now.
    function setMessages(key, value) {
        root.errorText = Library.setSteamValue(key, value)
        if (root.errorText === "")
            Notifications.pollMessages()
    }

    readonly property var messagePositions: [
        { id: "same", text: qsTr("Same as other messages") },
        { id: "bottom_center", text: qsTr("Bottom center") },
        { id: "bottom_left", text: qsTr("Bottom left") },
        { id: "bottom_right", text: qsTr("Bottom right") },
        { id: "top_left", text: qsTr("Top left") },
        { id: "top_right", text: qsTr("Top right") }
    ]

    function reveal(item) {
        if (item === "shortcuts")
            openPicker()
        else if (item === "signin")
            Qt.callLater(openSignIn)
        else if (item === "whole")
            Qt.callLater(() => root.flickable.contentY = Math.max(0, Math.min(wholeHeader.y,
                                   root.flickable.contentHeight - root.flickable.height)))
        else if (item === "messages")
            Qt.callLater(() => root.flickable.contentY = Math.max(0, Math.min(messagesHeader.y,
                                   root.flickable.contentHeight - root.flickable.height)))
        else if (item === "presets")
            Qt.callLater(() => root.flickable.contentY = Math.max(0, root.flickable.contentHeight - root.flickable.height))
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

    SettingsSectionHeader {
        id: messagesHeader
        text: qsTr("Friend messages")
    }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("A notice in the notification center and a message when a friend writes to you. It needs the sign-in "
                   + "above, only reads, and never replies or marks anything read.")
    }
    SettingsCard {
        SettingsLabeledRow {
            label: qsTr("Friend messages")
            note: qsTr("Tell me when a friend has written to me")
            SettingsSwitch {
                checked: root.steam.friendMessages
                onToggled: root.setMessages("friend_messages", checked)
            }
        }
        SettingsDivider {
            outset: true
            visible: Theme.settingsWindow.rowDividers
            Layout.topMargin: root.dividerGap
        }
        SettingsLabeledRow {
            Layout.topMargin: root.dividerGap
            enabled: root.steam.friendMessages
            label: qsTr("Show message text")
            note: qsTr("Off: only how many new messages")
            SettingsSwitch {
                checked: root.steam.messageText
                onToggled: root.setMessages("message_text", checked)
            }
        }
        SettingsDivider {
            outset: true
            visible: Theme.settingsWindow.rowDividers
            Layout.topMargin: root.dividerGap
        }
        SettingsLabeledRow {
            Layout.topMargin: root.dividerGap
            enabled: root.steam.friendMessages
            label: qsTr("Message position")
            note: qsTr("Apart from other messages")
            SettingsComboBox {
                Layout.preferredWidth: 200
                textRole: "text"
                model: root.messagePositions
                currentIndex: Math.max(0, root.messagePositions.findIndex(p => p.id === Theme.toast.messagesPosition))
                onActivated: index => Theme.setValue("toast", "messages_position", root.messagePositions[index].id)
            }
        }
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
            PresetDefaultRow {
                required property var modelData
                Layout.fillWidth: true
                entry: modelData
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
}
