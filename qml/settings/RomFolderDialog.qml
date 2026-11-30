pragma ComponentBehavior: Bound
import QtCore
import QtQuick
import QtQuick.Dialogs

FolderDialog {
    id: root

    signal picked(string path)
    signal closed()
    // Where it opens; empty = home.
    property string startFolder

    readonly property string home: decodeURIComponent(new URL(StandardPaths.writableLocation(StandardPaths.HomeLocation)).pathname)

    currentFolder: startFolder === "" ? StandardPaths.writableLocation(StandardPaths.HomeLocation)
                                      : "file://" + startFolder.split("/").map(encodeURIComponent).join("/")

    Component.onCompleted: open()
    onAccepted: {
        let path = decodeURIComponent(new URL(selectedFolder).pathname)
        if (path.startsWith(home + "/"))
            path = "~" + path.slice(home.length)
        picked(path)
        closed()
    }
    onRejected: closed()
}
