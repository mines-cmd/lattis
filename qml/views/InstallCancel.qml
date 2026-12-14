pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// "Cancel the install of <game>?": stops the installer if it runs, and asks whether the install folder and the prefix go
// to the trash with the game. Modeled on ProtonUninstall. Loaded on first use.
AppDialog {
    id: root

    carded: false
    size: "small"
    title: trashless !== "" ? qsTr("Delete it permanently?") : qsTr("Cancel the install of %1?").arg(game.title ?? "")

    property var game: ({})
    property var choices: ({})
    property string filesSize: ""
    property string prefixSize: ""
    property string trashless: ""
    // The installer was asked to stop and the game is removed when it has.
    property bool working: false
    readonly property bool reinstalling: game.reinstalling ?? false
    readonly property bool installerRuns: GameRunner.installing.includes(game.id ?? "")
    readonly property bool filesOffered: (choices.installDir ?? "") !== "" && (choices.installDirRefused ?? "") === ""
    readonly property bool prefixOffered: (choices.prefix ?? "") !== "" && (choices.prefixRefused ?? "") === ""
    readonly property int rowCount: (filesOffered ? 1 : 0) + (prefixOffered ? 1 : 0)
    // A tick only where a row can be switched off, so one row has none.
    readonly property bool tickable: rowCount > 1
    readonly property bool deletesFiles: filesOffered && (!tickable || filesBox.checked)
    readonly property bool deletesPrefix: prefixOffered && (!tickable || prefixBox.checked)

    signal done()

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
        choices = Library.uninstallChoices(g.id)
        open()
    }

    function stepForScreenshot(step) {
        switch (step) {
        case "files": filesBox.checked = !filesBox.checked; break
        case "prefix": prefixBox.checked = !prefixBox.checked; break
        case "run": run(trashless !== ""); break
        }
    }

    function start(permanent) {
        error.text = ""
        if (installerRuns) {
            const stopped = GameRunner.stopInstaller(game.id)
            if (stopped !== "") {
                error.text = stopped
                return
            }
            working = true
            return
        }
        run(permanent)
    }

    function run(permanent) {
        changed.text = ""
        const r = GameRunner.uninstallProton(game.id, deletesFiles, deletesPrefix, false, reinstalling ? "keep" : "remove", permanent,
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
        done()
    }

    closePolicy: working ? Popup.NoAutoClose : Popup.CloseOnEscape

    Connections {
        target: GameRunner
        function onInstallerEnded(id, result) {
            if (!root.working || id !== root.game.id)
                return
            root.working = false
            root.run(false)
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
            text: root.reinstalling ? (root.installerRuns ? qsTr("The installer is stopped, and the game stays in Lattis, not installed.")
                                                          : qsTr("The game stays in Lattis, not installed."))
                : root.installerRuns ? qsTr("The installer is stopped, and the game is removed from Lattis.")
                                     : qsTr("The game is removed from Lattis.")
                  + (root.rowCount > 0 ? " " + qsTr("What's deleted goes to the trash.") : "")
        }

        DialogRowBox {
            visible: root.rowCount > 0

            DialogRow {
                id: filesBox
                visible: root.filesOffered
                text: qsTr("Install folder")
                value: root.filesSize !== "" ? root.filesSize : qsTr("Adding up…")
                tip: root.choices.installDir ?? ""
                tickable: root.tickable
                checked: true
            }
            DialogRow {
                id: prefixBox
                visible: root.prefixOffered
                text: qsTr("Wine prefix")
                value: root.prefixSize !== "" ? root.prefixSize : qsTr("Adding up…")
                tip: root.choices.prefix ?? ""
                tickable: root.tickable
                checked: true
            }
        }

        DialogHint {
            visible: (root.choices.installDirRefused ?? "") !== ""
            indented: false
            color: Theme.gameEditor.warningColor
            textFormat: Text.PlainText
            text: qsTr("The install folder stays: %1.").arg(root.choices.installDirRefused ?? "")
        }
        DialogHint {
            visible: (root.choices.prefixRefused ?? "") !== ""
            indented: false
            color: Theme.gameEditor.warningColor
            textFormat: Text.PlainText
            text: qsTr("The Wine prefix stays: %1.").arg(root.choices.prefixRefused ?? "")
        }
        DialogHint {
            visible: root.prefixOffered && (root.choices.prefixForeign ?? false)
            indented: false
            text: qsTr("Lattis didn't make this prefix; another launcher may use it.")
        }
        DialogHint {
            visible: root.deletesFiles && (root.choices.prefixInFiles ?? false)
            indented: false
            color: Theme.gameEditor.warningColor
            text: qsTr("Its Wine prefix is inside the install folder: they go together.")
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

    footer: [
        SettingsButton {
            text: qsTr("Keep installing")
            enabled: !root.working
            onClicked: root.close()
        },
        SettingsButton {
            text: root.working ? qsTr("Stopping the installer")
                : root.trashless !== "" ? qsTr("Delete permanently")
                : qsTr("Cancel the install")
            danger: true
            enabled: !root.working
            onClicked: root.start(root.trashless !== "")
        }
    ]
}
