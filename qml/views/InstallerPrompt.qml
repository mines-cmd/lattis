pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// "<file> looks like an installer": install the game from it, or add the file itself as the game. Loaded on first use.
AppDialog {
    id: root

    property string file
    property string fileName

    signal install(string file)
    signal addAsGame(string file)

    function ask(path, name) {
        file = path
        fileName = name
        open()
    }

    carded: false
    size: "medium"
    title: qsTr("Install a game")
    subheader: Component {
        PlainLabel {
            color: Theme.gameEditor.hintColor
            elide: Text.ElideMiddle
            text: qsTr("%1 looks like an installer").arg(root.fileName)
        }
    }

    onOpened: installButton.forceActiveFocus()

    ChoiceList {
        choices: [
            { name: qsTr("Install the game"), text: qsTr("runs the installer with Proton, then finds the game it installed.") },
            { name: qsTr("Add as the game"), text: qsTr("adds this file as the game, as it is.") }
        ]
    }

    footer: [
        SettingsButton {
            text: qsTr("Cancel")
            onClicked: root.close()
        },
        SettingsButton {
            text: qsTr("Add as the game")
            onClicked: {
                root.close()
                root.addAsGame(root.file)
            }
        },
        SettingsButton {
            id: installButton
            text: qsTr("Install the game")
            primary: true
            onClicked: {
                root.close()
                root.install(root.file)
            }
        }
    ]
}
