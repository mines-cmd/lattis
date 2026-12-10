pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Remove from Lattis: what Lattis knows about the game goes, the game's own files stay. The same question from the
// game menu and from Properties.
AppDialog {
    id: root

    carded: false
    scrim: false
    title: qsTr("Remove %1?").arg(game.title ?? "")

    property var game: ({})
    // The game to select once this one has left the list.
    property string next: ""

    signal removed(string next)
    signal failed(string error)

    function ask(g, following) {
        game = g
        next = following ?? ""
        open()
    }

    function remove() {
        const e = Library.removeGame(game.id, true)
        close()
        if (e !== "")
            failed(e)
        else
            removed(next)
    }

    readonly property string keeps: game.platform === "steam"
        ? qsTr("Steam keeps your play time and achievements. Sync won't add it back.")
        : game.platform === "epic" ? qsTr("Epic keeps your play time. Sync won't add it back.")
        : Library.isScannedRom(game.id ?? "") ? qsTr("Your ROM file stays. Scans skip it from now on.")
        : (game.rom ?? false) ? qsTr("Your ROM file stays.")
        : qsTr("Your game files stay.")

    onOpened: cancelButton.forceActiveFocus()

    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.labelColor
        text: qsTr("Deletes its info, play time and art from Lattis.") + " " + root.keeps
    }

    footer: [
        SettingsButton {
            id: cancelButton
            text: qsTr("Cancel")
            onClicked: root.close()
        },
        SettingsButton {
            text: qsTr("Remove")
            danger: true
            onClicked: root.remove()
        }
    ]
}
