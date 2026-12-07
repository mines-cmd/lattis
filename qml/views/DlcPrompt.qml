pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// "Add <file>?": Add game, for a file only its name speaks for.
AppDialog {
    id: root

    property string file
    property string fileName

    signal confirmed(string file)

    function ask(path, name) {
        file = path
        fileName = name
        open()
    }

    carded: false
    title: qsTr("Add %1?").arg(fileName)

    onOpened: cancelButton.forceActiveFocus()

    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.labelColor
        text: qsTr("This might be DLC. If it is, install it in your emulator instead.")
    }

    footer: [
        SettingsButton {
            id: cancelButton
            text: qsTr("Cancel")
            onClicked: root.close()
        },
        SettingsButton {
            text: qsTr("Add game")
            primary: true
            onClicked: {
                root.close()
                root.confirmed(root.file)
            }
        }
    ]
}
