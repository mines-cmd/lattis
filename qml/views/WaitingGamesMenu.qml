pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// The games whose edits wait for Steam or Heroic, one entry each with what changed: the banner's and the notification
// center's Show with several of them. See docs/code/qml.md.
SettingsMenu {
    id: root

    // Each tagged with its launcher: {id, title, changes, launcher}.
    property var games: []

    signal gameRequested(string id)

    Instantiator {
        model: root.games
        delegate: SettingsMenuItem {
            required property var modelData
            text: modelData.changes !== "" ? qsTr("%1: %2 (%3)").arg(modelData.title).arg(modelData.changes).arg(modelData.launcher)
                                           : qsTr("%1 (%2)").arg(modelData.title).arg(modelData.launcher)
            onTriggered: root.gameRequested(modelData.id)
        }
        onObjectAdded: (index, object) => root.insertItem(index, object)
        onObjectRemoved: (index, object) => root.removeItem(object)
    }
}
