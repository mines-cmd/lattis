pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

AppDialog {
    id: root

    carded: true
    size: "small"
    scrim: false
    title: trashless !== "" ? qsTr("Delete it permanently?") : qsTr("Uninstall %1?").arg(game.title ?? "")

    property var game: ({})
    property var choices: ({})
    property string filesSize: ""
    property string prefixSize: ""
    property string trashless: ""
    readonly property bool running: GameRunner.running.includes(game.id ?? "")
    // From the choices, not the boxes' visibility: the boxes are out of sight while asking
    // about a folder there's no trash for.
    readonly property bool deletesFiles: filesBox.checked && (choices.installDir ?? "") !== ""
                                         && (choices.installDirRefused ?? "") === ""
    readonly property string prefixRefused: choices.prefixRefused ?? ""
    readonly property bool prefixChosen: choices.prefixChosen ?? false
    readonly property bool deletesPrefix: prefixBox.checked && (choices.prefix ?? "") !== "" && prefixRefused === ""
    // The game is installed inside its prefix, so it goes with it.
    readonly property bool takesGame: deletesPrefix && (choices.filesInPrefix ?? false)
    readonly property bool linux: game.platform === "linux"
    readonly property bool shortcutOffered: !linux && !(game.uninstalled ?? false)
    // Deleting the files takes the shortcut too: nothing would be left for it to run.
    readonly property bool removesShortcut: shortcutOffered && (deletesFiles || takesGame || steamBox.checked)
    readonly property bool removes: removeRadio.checked
    readonly property string action: removes ? "remove" : hideRadio.checked ? "hide" : "keep"
    readonly property string currentAction: (game.hidden ?? false) ? "hide" : "keep"
    readonly property bool nothingToDo: !deletesFiles && !deletesPrefix && !removesShortcut && action === currentAction

    signal done(bool removed)

    function ask(g) {
        game = g
        filesSize = ""
        prefixSize = ""
        trashless = ""
        error.text = ""
        changed.text = ""
        filesBox.checked = false
        prefixBox.checked = false
        steamBox.checked = false
        keepRadio.checked = !(g.hidden ?? false)
        hideRadio.checked = g.hidden ?? false
        choices = Library.uninstallChoices(g.id)
        open()
    }

    function stepForScreenshot(step) {
        switch (step) {
        case "files": filesBox.toggle(); filesBox.toggled(); break
        case "prefix": prefixBox.toggle(); prefixBox.toggled(); break
        case "remove": removeRadio.checked = true; break
        case "run": run(trashless !== ""); break
        }
    }

    function run(permanent) {
        changed.text = ""
        const r = GameRunner.uninstallProton(game.id, deletesFiles, deletesPrefix, removesShortcut, action, permanent,
                                             choices.prefix ?? "")
        if (r.trashless) {
            trashless = r.trashless
            return
        }
        trashless = ""
        if (r.prefixChanged) {
            prefixBox.checked = false
            prefixSize = ""
            choices = Library.uninstallChoices(game.id)
            changed.text = r.error
            error.text = ""
            return
        }
        if (r.error) {
            error.text = r.error
            return
        }
        close()
        done(removes)
    }

    width: Math.min(Theme.gameEditor.uninstallWidth, parent.width - 2 * Theme.gameEditor.padding)
    closePolicy: Popup.CloseOnEscape

    Connections {
        target: Library
        function onUninstallSizes(id, installDir, prefix) {
            if (id !== root.game.id)
                return
            root.filesSize = installDir
            root.prefixSize = prefix
        }
    }

    Label {
        visible: root.trashless !== ""
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.labelColor
        textFormat: Text.PlainText
        text: qsTr("There's no trash for %1, so it can only be deleted for good. This can't be undone.")
                  .arg(root.trashless)
    }

    ColumnLayout {
        visible: root.trashless === ""
        Layout.fillWidth: true
        spacing: Theme.gameEditor.rowSpacing

        DialogColumnCard {
            visible: (root.choices.installDir ?? "") !== "" || (root.choices.prefix ?? "") !== ""
                     || root.shortcutOffered

            RowLayout {
                visible: (root.choices.installDir ?? "") !== "" || root.shortcutOffered
                Layout.fillWidth: true
                spacing: Theme.layout.spacing

                ColumnLayout {
                    visible: (root.choices.installDir ?? "") !== ""
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.alignment: Qt.AlignTop
                    spacing: 2

                    SettingsCheckBox {
                        id: filesBox
                        visible: (root.choices.installDirRefused ?? "") === ""
                        text: qsTr("Delete the game's files")
                        onToggled: if (checked) steamBox.checked = true
                    }
                    DialogPathHint {
                        text: root.choices.installDir ?? ""
                    }
                    DialogHint {
                        text: (root.choices.installDirRefused ?? "") !== ""
                              ? qsTr("They stay: %1.").arg(root.choices.installDirRefused)
                              : root.filesSize !== "" ? root.filesSize : qsTr("Adding up…")
                    }
                    DialogHint {
                        visible: filesBox.visible && (root.choices.prefixInFiles ?? false)
                        color: Theme.gameEditor.warningColor
                        text: qsTr("Its Wine prefix is inside this folder: the game's saves and settings go too.")
                    }
                    // A Linux game's saves are its own business: often in ~/.local/share or ~/.config.
                    DialogHint {
                        visible: root.linux && root.deletesFiles
                        text: root.removes
                              ? qsTr("Saves the game keeps elsewhere, like in ~/.local/share, stay.")
                              : qsTr("Kept, it shows as not installed; locating its program brings it back. "
                                     + "Saves the game keeps elsewhere, like in ~/.local/share, stay.")
                    }
                }

                ColumnLayout {
                    visible: root.shortcutOffered
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.alignment: Qt.AlignTop
                    spacing: 2

                    SettingsCheckBox {
                        id: steamBox
                        enabled: !root.deletesFiles && !root.takesGame
                        text: qsTr("Remove its shortcut from Steam")
                    }
                    DialogHint {
                        text: {
                            if (root.deletesFiles)
                                return qsTr("It goes with the game's files: nothing would be left for it to run.")
                            if (root.takesGame)
                                return qsTr("It goes with the game, which is inside the prefix: nothing would be "
                                            + "left for it to run.")
                            if (root.removesShortcut)
                                return root.removes ? qsTr("Its Proton setting goes too.")
                                                    : qsTr("The game stays as not installed; locating its program "
                                                           + "adds the shortcut again.")
                            if (root.removes && root.deletesPrefix && root.prefixChosen)
                                return qsTr("Steam keeps it, with its art and Proton setting, but no longer pointed "
                                            + "at the deleted prefix once Steam is closed.")
                            return root.removes ? qsTr("Steam keeps it as it is, with its art and Proton setting; "
                                                       + "Settings → Steam → “Add existing shortcuts…” brings "
                                                       + "it back.")
                                                : qsTr("It stays in Steam as it is.")
                        }
                    }
                }
            }

            ColumnLayout {
                visible: (root.choices.prefix ?? "") !== ""
                Layout.fillWidth: true
                spacing: 2

                SettingsCheckBox {
                    id: prefixBox
                    enabled: root.prefixRefused === ""
                    text: qsTr("Delete its Wine prefix")
                    onToggled: if (checked && (root.choices.filesInPrefix ?? false)) steamBox.checked = true
                }
                DialogPathHint {
                    textFormat: Text.PlainText
                    text: root.choices.prefix ?? ""
                }
                DialogHint {
                    visible: root.prefixRefused !== ""
                    color: Theme.gameEditor.warningColor
                    textFormat: Text.PlainText
                    text: qsTr("It stays: %1.").arg(root.prefixRefused)
                }
                DialogHint {
                    visible: root.prefixRefused === "" && (root.choices.filesInPrefix ?? false)
                    color: Theme.gameEditor.warningColor
                    text: qsTr("The game is installed inside this prefix: it goes too.")
                }
                DialogHint {
                    // Lattis makes a chosen folder again for a game it still has; Steam its own.
                    readonly property string again: !root.deletesPrefix || root.removesShortcut ? ""
                        : !root.prefixChosen ? qsTr("Steam makes a new one the next time the game starts.")
                        : root.removes ? "" : qsTr("Lattis makes a new one the next time the game starts.")
                    visible: root.prefixRefused === ""
                    text: (root.prefixSize !== "" ? root.prefixSize : qsTr("Adding up…")) + "  ·  "
                          + qsTr("It holds the game's saves and settings.") + (again !== "" ? " " + again : "")
                }
                DialogHint {
                    visible: root.prefixRefused === "" && (root.choices.prefixForeign ?? false)
                    text: qsTr("Lattis didn't make this prefix; another launcher may use it.")
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.gameEditor.rowSpacing
            spacing: Theme.layout.spacing

            Label {
                Layout.alignment: Qt.AlignBaseline
                text: qsTr("In the library")
                color: Theme.gameEditor.headingColor
                font.weight: Theme.font.strongWeight
            }
            Label {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignBaseline
                horizontalAlignment: Text.AlignRight
                wrapMode: Text.WordWrap
                color: Theme.gameEditor.hintColor
                font.pixelSize: Theme.gameEditor.hintFontSize
                text: root.removes ? qsTr("Its game file and art go")
                    : root.action === "hide" ? qsTr("Stays hidden, with its play time, tags and art")
                    : qsTr("Stays in the list, with its play time, tags and art")
            }
        }
        DialogColumnCard {
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.layout.spacing

                SettingsRadioButton {
                    id: keepRadio
                    text: qsTr("Keep it")
                }
                SettingsRadioButton {
                    id: hideRadio
                    text: qsTr("Keep it, hidden")
                }
                SettingsRadioButton {
                    id: removeRadio
                    text: qsTr("Remove it from the library")
                }
            }
        }

        Label {
            visible: filesBox.checked || prefixBox.checked
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.gameEditor.labelColor
            text: qsTr("What's deleted goes to the trash.")
        }
    }

    Label {
        id: changed
        visible: text !== ""
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.warningColor
        text: ""
    }
    Label {
        id: error
        visible: text !== ""
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.errorColor
        text: ""
    }
    PlainLabel {
        visible: root.running
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.errorColor
        text: qsTr("%1 is running; close it first.").arg(root.game.title ?? "")
    }

    footer: [
        SettingsButton {
            text: qsTr("Cancel")
            onClicked: root.close()
        },
        SettingsButton {
            text: root.trashless !== "" ? qsTr("Delete permanently")
                : root.removes ? qsTr("Remove")
                : root.deletesFiles || (root.removesShortcut && root.deletesPrefix) ? qsTr("Uninstall")
                : root.removesShortcut ? qsTr("Remove from Steam")
                : root.deletesPrefix ? qsTr("Delete prefix")
                : root.nothingToDo ? qsTr("Uninstall")
                : root.action === "hide" ? qsTr("Hide") : qsTr("Unhide")
            danger: root.removes || root.deletesFiles || root.deletesPrefix || root.removesShortcut
            primary: !danger
            enabled: !root.running && !root.nothingToDo
            onClicked: root.run(root.trashless !== "")
        }
    ]
}
