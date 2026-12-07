pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// What the folder scan couldn't tell apart from DLC: ticked files are left out, the others added.
AppDialog {
    id: root

    property var files: []
    property var ticked: []

    signal postponed(var ids)
    signal failed(string title, string error)

    function ask(list) {
        files = list
        ticked = list.filter(f => f.dlc).map(f => f.id)
        answered = false
        open()
    }

    property bool answered: false
    function confirm() {
        answered = true
        const error = Library.answerUnsureRoms(files.map(f => f.id), ticked)
        if (error !== "") {
            postponed(files.map(f => f.id))
            failed(qsTr("Couldn't save your answer"), error)
        }
        close()
    }

    carded: false
    size: "medium"
    title: qsTr("Are any of these DLC?")

    onOpened: forceActiveFocus()
    onClosed: {
        if (!answered)
            postponed(files.map(f => f.id))
    }

    DialogHint {
        indented: false
        font.pixelSize: Theme.font.size
        text: qsTr("Tick the DLC files. They won't be added to your library.")
    }

    CheckList {
        Layout.fillWidth: true
        noun: qsTr("files")
        model: root.files.map(f => ({ id: f.id, title: f.fileName, info: f.platformName }))
        ticked: root.ticked
        withSelectAll: root.files.length > 1
        maxListHeight: Theme.collections.importListHeight
        onToggled: id => root.ticked = root.ticked.includes(id) ? root.ticked.filter(t => t !== id) : root.ticked.concat(id)
        onToggledMany: (ids, on) => root.ticked = on ? root.ticked.concat(ids) : root.ticked.filter(id => !ids.includes(id))
    }

    footer: [
        SettingsButton {
            text: qsTr("Not now")
            onClicked: root.close()
        },
        SettingsButton {
            text: qsTr("Done")
            primary: true
            onClicked: root.confirm()
        }
    ]
}
