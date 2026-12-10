pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Uninstall for an emulated ROM game: its ROM file goes to the trash.
AppDialog {
    id: root

    carded: false
    size: "small"
    scrim: false
    title: trashless !== "" ? qsTr("Delete it permanently?") : qsTr("Uninstall %1?").arg(game.title ?? "")

    property var game: ({})
    property var rom: ({})
    property string trashless: ""
    // The game to select once the dialog took the game out of the list.
    property string next: ""
    readonly property bool running: GameRunner.running.includes(game.id ?? "")
    readonly property bool removes: alsoRemove.checked

    signal done(bool removed)

    function ask(g) {
        game = g
        trashless = ""
        error.text = ""
        alsoRemove.checked = false
        rom = Library.romUninstallInfo(g.id)
        open()
    }

    function run() {
        error.text = ""
        const r = GameRunner.uninstallRom(game.id, trashless !== "", removes)
        if (r.trashless) {
            trashless = r.trashless
        } else if (r.error) {
            error.text = r.error
        } else {
            close()
            done(removes)
        }
    }

    onOpened: cancelButton.forceActiveFocus()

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
            text: qsTr("Moves the ROM file to the trash.")
        }
        DialogRowBox {
            DialogRow {
                text: root.rom.fileName ?? ""
                value: root.rom.size ?? ""
                tip: root.rom.path ?? ""
            }
        }
        DialogAlsoRemove {
            id: alsoRemove
            hint: qsTr("Deletes its info, play time and art; scans skip the file.")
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
            onClicked: root.close()
        },
        SettingsButton {
            text: root.trashless !== "" ? qsTr("Delete permanently")
                : root.removes ? qsTr("Uninstall and remove") : qsTr("Uninstall")
            danger: true
            enabled: !root.running && (root.rom.fileName ?? "") !== ""
            onClicked: root.run()
        }
    ]
}
