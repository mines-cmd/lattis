pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// See docs/code/qml.md.
SettingsMenu {
    id: root

    signal failed(string title, string error)

    pops: true
    checkColumn: true

    function report(title, error) {
        if (error !== "")
            failed(title, error)
    }

    component StatusRow: MenuCheckRow {
        property string name
        // What Steam says, not what was clicked: the check moves when the file changes.
        checked: SteamStatus.status === name
        enabled: SteamStatus.running
        onToggled: {
            root.close()
            root.report(qsTr("Couldn't set your Steam status"), SteamStatus.setStatus(name))
        }
    }

    StatusRow { name: "online"; text: qsTr("Online") }
    StatusRow { name: "away"; text: qsTr("Away") }
    StatusRow { name: "invisible"; text: qsTr("Invisible") }
    SettingsMenuSeparator {}
    SettingsMenuItem {
        text: qsTr("Open friends list")
        onTriggered: root.report(qsTr("Couldn't open Steam"), SteamStatus.openFriends())
    }
}
