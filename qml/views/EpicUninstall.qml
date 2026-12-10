pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

AppDialog {
    id: root

    carded: false
    size: "small"
    title: trashless !== "" ? qsTr("Delete it permanently?") : qsTr("Uninstall %1?").arg(game.title ?? "")

    property var game: ({})
    property var choices: ({})
    property string filesSize: ""
    property string prefixSize: ""
    property string trashless: ""
    property bool working: false
    readonly property bool running: GameRunner.running.includes(game.id ?? "")
    readonly property bool hasFiles: (choices.installDir ?? "") !== "" && (choices.installDirRefused ?? "") === ""
    readonly property bool hasPrefix: (choices.prefix ?? "") !== ""
    // A tick only where a row can be switched off, so one row has none.
    readonly property bool tickable: hasFiles && hasPrefix
    readonly property bool deletesFiles: hasFiles && (!tickable || filesBox.checked)
    readonly property bool deletesPrefix: hasPrefix && (!tickable || prefixBox.checked)
    readonly property bool removes: alsoRemove.checked

    signal done(bool removed)

    function ask(g) {
        game = g
        filesSize = ""
        prefixSize = ""
        trashless = ""
        working = false
        error.text = ""
        filesBox.checked = true
        prefixBox.checked = true
        alsoRemove.checked = false
        choices = Library.epicUninstallChoices(g.id)
        open()
    }

    function run() {
        error.text = ""
        const permanent = trashless !== ""
        const e = GameRunner.uninstallEpic(game.id, deletesFiles && !permanent, deletesPrefix, permanent)
        if (e !== "")
            error.text = e
        else
            working = true
    }

    closePolicy: working ? Popup.NoAutoClose : Popup.CloseOnEscape

    onOpened: cancelButton.forceActiveFocus()

    Connections {
        target: Library
        function onUninstallSizes(id, installDir, prefix) {
            if (id !== root.game.id)
                return
            root.filesSize = installDir
            root.prefixSize = prefix
        }
    }
    Connections {
        target: GameRunner
        function onEpicUninstalled(id, result) {
            if (id !== root.game.id)
                return
            root.working = false
            if (result.trashless) {
                root.trashless = result.trashless
            } else if (result.error) {
                error.text = result.error
            } else {
                const e = root.removes ? Library.removeGame(id, true) : ""
                if (e !== "") {
                    error.text = e
                    return
                }
                root.close()
                root.done(root.removes)
            }
        }
    }

    Label {
        visible: root.trashless !== ""
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.labelColor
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
            text: !root.hasFiles && !root.hasPrefix ? qsTr("The game's files are gone already.")
                : qsTr("Deletes the game's files. What's deleted goes to the trash.")
        }

        DialogRowBox {
            visible: root.hasFiles || root.hasPrefix

            DialogRow {
                id: filesBox
                visible: root.hasFiles
                text: qsTr("Game files")
                value: root.filesSize !== "" ? root.filesSize : qsTr("Adding up…")
                tip: root.choices.installDir ?? ""
                tickable: root.tickable
                checked: true
            }
            DialogRow {
                id: prefixBox
                visible: root.hasPrefix
                text: qsTr("Wine prefix")
                value: qsTr("saves and settings") + "  ·  " + (root.prefixSize !== "" ? root.prefixSize : qsTr("Adding up…"))
                tip: root.choices.prefix ?? ""
                tickable: root.tickable
                checked: true
            }
        }

        Label {
            visible: (root.choices.installDirRefused ?? "") !== ""
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.gameEditor.warningColor
            text: qsTr("The game's files stay: %1.").arg(root.choices.installDirRefused ?? "")
        }
        Label {
            visible: root.hasFiles && !GameRunner.legendaryFound()
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.gameEditor.errorColor
            text: qsTr("Legendary isn't found; uninstall the game in Heroic.")
        }

        DialogAlsoRemove {
            id: alsoRemove
            busy: root.working
            hint: qsTr("Deletes its info, play time and art; sync won't add it back.")
        }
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
            id: cancelButton
            text: qsTr("Cancel")
            enabled: !root.working
            onClicked: root.close()
        },
        SettingsButton {
            text: root.working ? qsTr("Uninstalling…")
                : root.trashless !== "" ? qsTr("Delete permanently")
                : root.removes ? qsTr("Uninstall and remove") : qsTr("Uninstall")
            danger: true
            enabled: !root.running && !root.working
                     && ((root.deletesFiles && GameRunner.legendaryFound()) || (!root.deletesFiles && root.deletesPrefix))
            onClicked: root.run()
        }
    ]
}
