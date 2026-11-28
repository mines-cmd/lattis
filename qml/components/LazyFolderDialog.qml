pragma ComponentBehavior: Bound
import QtQuick

Loader {
    id: root

    property string title
    signal picked(string path)

    active: false
    sourceComponent: RomFolderDialog {
        title: root.title
        onPicked: path => root.picked(path)
        onClosed: root.active = false
    }
}
