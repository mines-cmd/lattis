pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// See docs/code/qml.md.
SettingsMenu {
    id: root

    property var pin: ({})

    signal editRequested(string id)
    signal iconRequested(string id)
    signal unpinRequested(string id)

    pops: true

    SettingsMenuItem {
        iconPath: Icons.gear
        text: qsTr("Edit")
        onTriggered: Qt.callLater(root.editRequested, root.pin.id)
    }
    SettingsMenuItem {
        iconPath: Icons.forCollection(root.pin.icon ?? "")
        text: qsTr("Icon")
        onTriggered: root.iconRequested(root.pin.id)
    }
    SettingsMenuItem {
        iconPath: Icons.pinOffLine
        text: qsTr("Unpin")
        onTriggered: Qt.callLater(root.unpinRequested, root.pin.id)
    }
}
