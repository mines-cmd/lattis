pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

AppDialog {
    id: root

    property var game: ({})
    readonly property bool queued: game.shortcutQueued ?? false

    signal failed(string title, string error)

    function ask(g) {
        game = g
        open()
    }

    function run(restart) {
        close()
        const e = restart ? GameRunner.restartSteamAndLaunch(game.id) : GameRunner.launch(game.id)
        if (e !== "")
            failed(qsTr("Couldn't launch %1").arg(game.title), e)
    }

    carded: false
    title: qsTr("Restart Steam to launch?")

    onOpened: restartButton.forceActiveFocus()

    PlainLabel {
        Layout.fillWidth: true
        Layout.topMargin: -Theme.layout.spacingSmall
        text: root.game.title ?? ""
        color: Theme.gameEditor.hintColor
        elide: Text.ElideRight
    }

    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.labelColor
        text: root.queued
              ? qsTr("Its shortcut isn't in Steam yet. Steam only takes it while it's closed.")
              : root.game.platform === "proton"
              ? qsTr("Launch options, the Proton version or the shortcut changed here. Steam only takes them "
                     + "while it's closed.")
              : qsTr("Launch options or the Proton version changed here. Steam only takes them while it's closed.")
    }

    ChoiceList {
        choices: [{ name: qsTr("Restart Steam"),
                    text: root.queued ? qsTr("closes it, adds the shortcut, starts the game.")
                                      : qsTr("closes it, applies the changes, starts the game.") }]
            .concat(root.queued ? [] : [{ name: qsTr("Old options"),
                                          text: qsTr("keeps Steam open; the changes wait for the next restart.") }])
    }

    footerStart: [
        SettingsButton {
            // Steam can't launch a shortcut it doesn't have yet.
            visible: !root.queued
            text: qsTr("Launch with old options")
            flat: true
            onClicked: root.run(false)
        }
    ]

    footer: [
        SettingsButton {
            text: qsTr("Cancel")
            onClicked: root.close()
        },
        SettingsButton {
            id: restartButton
            text: qsTr("Restart Steam and launch")
            primary: true
            onClicked: root.run(true)
        }
    ]
}
