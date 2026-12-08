pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// "Remove mod managers from Steam?": their shortcuts aren't needed once umu-launcher runs them.
AppDialog {
    id: root

    property var names: []
    property bool steamRunning: false

    signal failed(string title, string error)

    function ask(managers, running) {
        names = managers
        steamRunning = running
        open()
    }

    function remove() {
        close()
        let error = Library.removeModManagerShortcuts()
        // With Steam closed the queue is written at once.
        if (error === "" && steamRunning)
            error = GameRunner.closeSteamAndApply()
        if (error !== "")
            failed(qsTr("Couldn't remove it from Steam"), error)
    }

    carded: false
    title: names.length === 1 ? qsTr("Remove %1 from Steam?").arg(names[0]) : qsTr("Remove mod managers from Steam?")

    onOpened: removeButton.forceActiveFocus()

    PlainLabel {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.labelColor
        text: (root.names.length === 1
               ? qsTr("It runs with umu-launcher now, so its Steam shortcut isn't needed.")
               : qsTr("%1 run with umu-launcher now, so their Steam shortcuts aren't needed.")
                     .arg(qsTr("%1 and %2").arg(root.names.slice(0, -1).join(", ")).arg(root.names[root.names.length - 1])))
              + " " + qsTr("Steam has to be closed for this. Wine prefixes are kept.")
    }
    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.labelColor
        text: qsTr("Don't remove such a shortcut by hand in Steam: that deletes its prefix.")
    }

    footer: [
        SettingsButton {
            text: root.names.length === 1 ? qsTr("Keep it") : qsTr("Keep them")
            onClicked: {
                root.close()
                const error = Library.keepModManagerShortcuts()
                if (error !== "")
                    root.failed(qsTr("Couldn't save the answer"), error)
            }
        },
        SettingsButton {
            id: removeButton
            text: root.steamRunning ? qsTr("Close Steam and remove") : qsTr("Remove")
            primary: true
            onClicked: root.remove()
        }
    ]
}
