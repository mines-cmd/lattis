pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

AppDialog {
    id: root

    carded: false
    size: "small"
    scrim: false
    title: trashless !== "" ? qsTr("Delete it permanently?") : qsTr("Uninstall %1?").arg(game.title ?? "")

    property var game: ({})
    property var choices: ({})
    property string filesSize: ""
    property string prefixSize: ""
    property string trashless: ""
    // flatpak takes a while to remove an app.
    property bool working: false
    readonly property string flatpak: game.flatpak ?? ""
    readonly property bool running: GameRunner.running.includes(game.id ?? "")
    // From the choices, not the rows' visibility: the rows are out of sight while asking about a folder there's no
    // trash for.
    readonly property string filesRefused: choices.installDirRefused ?? ""
    readonly property string prefixRefused: choices.prefixRefused ?? ""
    readonly property bool filesOffered: (choices.installDir ?? "") !== "" && filesRefused === ""
    readonly property bool prefixOffered: (choices.prefix ?? "") !== "" && prefixRefused === ""
    readonly property bool prefixChosen: choices.prefixChosen ?? false
    readonly property bool linux: game.platform === "linux"
    readonly property bool shortcutOffered: !linux && !(game.uninstalled ?? false)
    readonly property int rowCount: (filesOffered ? 1 : 0) + (prefixOffered ? 1 : 0) + (shortcutOffered ? 1 : 0)
                                    + (flatpak !== "" ? 1 : 0)
    // A tick only where a row can be switched off, so one row has none.
    readonly property bool tickable: rowCount > 1
    readonly property bool deletesFiles: filesOffered && (!tickable || filesBox.checked)
    readonly property bool deletesPrefix: prefixOffered && (!tickable || prefixBox.checked)
    // The game is installed inside its prefix, so it goes with it.
    readonly property bool takesGame: deletesPrefix && (choices.filesInPrefix ?? false)
    // Deleting the files takes the shortcut too: nothing would be left for it to run.
    readonly property bool removesShortcut: shortcutOffered && (deletesFiles || takesGame || !tickable || steamBox.checked)
    readonly property bool removes: alsoRemove.checked
    readonly property string action: removes ? "remove" : (game.hidden ?? false) ? "hide" : "keep"
    readonly property bool nothingToDo: flatpak === "" && !deletesFiles && !deletesPrefix && !removesShortcut && !removes

    signal done(bool removed)

    function ask(g) {
        game = g
        filesSize = ""
        prefixSize = ""
        trashless = ""
        working = false
        error.text = ""
        changed.text = ""
        filesBox.checked = true
        prefixBox.checked = true
        steamBox.checked = true
        alsoRemove.checked = false
        choices = Library.uninstallChoices(g.id)
        open()
    }

    function stepForScreenshot(step) {
        switch (step) {
        case "files": filesBox.checked = !filesBox.checked; filesBox.toggled(); break
        case "prefix": prefixBox.checked = !prefixBox.checked; break
        case "remove": alsoRemove.checked = true; break
        case "run": run(trashless !== ""); break
        }
    }

    function run(permanent) {
        changed.text = ""
        if (flatpak !== "") {
            error.text = GameRunner.uninstallFlatpak(game.id, action)
            working = error.text === ""
            return
        }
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

    closePolicy: working ? Popup.NoAutoClose : Popup.CloseOnEscape

    Connections {
        target: GameRunner
        function onFlatpakUninstalled(id, problem) {
            if (!root.working || id !== root.game.id)
                return
            root.working = false
            if (problem !== "") {
                error.text = problem
                return
            }
            root.close()
            root.done(root.removes)
        }
    }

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

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.gameEditor.labelColor
            textFormat: Text.PlainText
            text: root.flatpak !== ""
                  ? qsTr("Uninstalls the Flatpak. Its saves and settings in ~/.var/app/%1 stay.").arg(root.flatpak)
                  : root.rowCount === 0 ? qsTr("Nothing of the game's is left to delete.")
                  : qsTr("Deletes the game's files. What's deleted goes to the trash.")
        }

        DialogRowBox {
            visible: root.rowCount > 0

            DialogRow {
                visible: root.flatpak !== ""
                text: qsTr("The Flatpak")
                value: root.flatpak
            }
            DialogRow {
                id: filesBox
                visible: root.filesOffered
                text: qsTr("Game files")
                value: root.filesSize !== "" ? root.filesSize : qsTr("Adding up…")
                tip: root.choices.installDir ?? ""
                tickable: root.tickable
                checked: true
                onToggled: if (checked) steamBox.checked = true
            }
            DialogRow {
                id: prefixBox
                visible: root.prefixOffered
                text: qsTr("Wine prefix")
                value: qsTr("saves and settings") + "  ·  " + (root.prefixSize !== "" ? root.prefixSize : qsTr("Adding up…"))
                tip: root.choices.prefix ?? ""
                tickable: root.tickable
                checked: true
                onToggled: if (checked && (root.choices.filesInPrefix ?? false)) steamBox.checked = true
            }
            DialogRow {
                id: steamBox
                visible: root.shortcutOffered
                text: qsTr("Steam shortcut")
                tickable: root.tickable
                locked: root.deletesFiles || root.takesGame
                checked: true
                tip: {
                    if (root.deletesFiles)
                        return qsTr("It goes with the game's files: nothing would be left for it to run.")
                    if (root.takesGame)
                        return qsTr("It goes with the game, which is inside the prefix: nothing would be left for it to run.")
                    if (root.removesShortcut)
                        return root.removes ? qsTr("Its Proton setting goes too.")
                                            : qsTr("The game stays as not installed; locating its program adds the shortcut again.")
                    return root.removes ? qsTr("Steam keeps it as it is, with its art and Proton setting; "
                                               + "Settings → Steam → “Add existing shortcuts…” brings it back.")
                                        : qsTr("It stays in Steam as it is.")
                }
            }
        }

        DialogHint {
            visible: root.filesRefused !== ""
            indented: false
            color: Theme.gameEditor.warningColor
            textFormat: Text.PlainText
            text: qsTr("The game's files stay: %1.").arg(root.filesRefused)
        }
        DialogHint {
            visible: root.prefixRefused !== ""
            indented: false
            color: Theme.gameEditor.warningColor
            textFormat: Text.PlainText
            text: qsTr("The Wine prefix stays: %1.").arg(root.prefixRefused)
        }
        DialogHint {
            visible: root.deletesFiles && (root.choices.prefixInFiles ?? false)
            indented: false
            color: Theme.gameEditor.warningColor
            text: qsTr("Its Wine prefix is inside the game's folder: the game's saves and settings go too.")
        }
        DialogHint {
            visible: root.prefixOffered && (root.choices.filesInPrefix ?? false)
            indented: false
            color: Theme.gameEditor.warningColor
            text: qsTr("The game is installed inside its Wine prefix: they go together.")
        }
        DialogHint {
            visible: root.prefixOffered && (root.choices.prefixForeign ?? false)
            indented: false
            text: qsTr("Lattis didn't make this prefix; another launcher may use it.")
        }
        DialogHint {
            visible: root.flatpak !== "" && (root.choices.systemToo ?? false)
            indented: false
            color: Theme.gameEditor.warningColor
            text: qsTr("It's also installed for the whole system: that copy stays, so the game still reads as installed.")
        }

        DialogAlsoRemove {
            id: alsoRemove
            busy: root.working
            hint: qsTr("Deletes its info, play time and art.")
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
            enabled: !root.working
            onClicked: root.close()
        },
        SettingsButton {
            text: root.working ? qsTr("Uninstalling")
                : root.trashless !== "" ? qsTr("Delete permanently")
                : root.removes ? qsTr("Uninstall and remove") : qsTr("Uninstall")
            danger: true
            enabled: !root.running && !root.working && !root.nothingToDo
            onClicked: root.run(root.trashless !== "")
        }
    ]
}
