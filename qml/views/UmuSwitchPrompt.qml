pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// "Run <game> with umu-launcher?": a Steam game's shortcut leaves Steam, which only takes that while it's closed.
AppDialog {
    id: root

    property var game: ({})
    property bool steamRunning: false

    signal confirmed(bool closeSteam)

    function ask(g, running) {
        game = g
        steamRunning = running
        open()
    }

    carded: false
    title: qsTr("Run %1 with umu-launcher?").arg(game.title ?? "")

    onOpened: switchButton.forceActiveFocus()

    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.labelColor
        text: qsTr("Its shortcut will be removed from Steam, which has to be closed first. The prefix, art and "
                   + "play time are kept, and Steam's play time is added to Lattis's. You can switch back at any time.")
    }

    footer: [
        SettingsButton {
            text: qsTr("Cancel")
            onClicked: root.close()
        },
        SettingsButton {
            id: switchButton
            text: root.steamRunning ? qsTr("Close Steam and switch") : qsTr("Switch")
            primary: true
            onClicked: {
                root.close()
                root.confirmed(root.steamRunning)
            }
        }
    ]
}
