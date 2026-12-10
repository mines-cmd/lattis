pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

AppDialog {
    id: root

    property var game: ({})
    // The game to select once the dialog took the game out of the list.
    property string next: ""

    signal failed(string title, string error)
    signal done(bool removed)

    function ask(g) {
        game = g
        alsoRemove.checked = false
        open()
    }

    // Steam asks to confirm and deletes the files on its own; Lattis can't see the answer, so the tick removes the
    // game as soon as Steam has been asked.
    function uninstall() {
        const removes = alsoRemove.checked
        close()
        let e = GameRunner.uninstall(game.id)
        if (e === "" && removes)
            e = Library.removeGame(game.id, true)
        if (e !== "")
            failed(qsTr("Couldn't uninstall %1").arg(game.title), e)
        else
            done(removes)
    }

    carded: false
    scrim: false
    title: qsTr("Uninstall %1?").arg(game.title ?? "")

    onOpened: cancelButton.forceActiveFocus()

    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.labelColor
        text: qsTr("Steam deletes the game's files. It stays in your list as not installed.")
    }

    DialogAlsoRemove {
        id: alsoRemove
        hint: qsTr("Deletes its info, play time and art; sync won't add it back.")
    }

    footer: [
        SettingsButton {
            id: cancelButton
            text: qsTr("Cancel")
            onClicked: root.close()
        },
        SettingsButton {
            text: alsoRemove.checked ? qsTr("Uninstall and remove") : qsTr("Uninstall")
            danger: true
            onClicked: root.uninstall()
        }
    ]
}
