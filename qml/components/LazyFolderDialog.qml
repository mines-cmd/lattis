pragma ComponentBehavior: Bound
import QtQuick

Loader {
    id: root

    property string title
    property string startFolder
    signal picked(string path)

    active: false
    sourceComponent: RomFolderDialog {
        title: root.title
        startFolder: root.startFolder
        onPicked: path => root.picked(path)
        onClosed: root.active = false
    }
}
