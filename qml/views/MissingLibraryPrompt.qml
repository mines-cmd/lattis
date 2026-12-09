pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    // Where the library is missing from, as shown.
    property string target

    signal quitRequested()
    signal continued()

    function ask(shownTarget) {
        target = shownTarget
        open()
    }

    carded: false
    title: qsTr("Your library isn't connected")
    // Only the two buttons answer it: nothing behind it is the library.
    closePolicy: Popup.NoAutoClose
    onOpened: quitButton.forceActiveFocus()

    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        // A path is outside text.
        textFormat: Text.PlainText
        color: Theme.gameEditor.labelColor
        text: qsTr("Your library is on %1, which isn't connected.").arg(root.target)
    }

    DialogHint {
        indented: false
        text: qsTr("Connect it and start Lattis again to get your games back. Until then Lattis can run on a new "
                   + "empty library, which is thrown away when it closes; your library isn't touched.")
    }

    footer: [
        SettingsButton {
            id: quitButton
            text: qsTr("Quit")
            onClicked: root.quitRequested()
        },
        SettingsButton {
            text: qsTr("Use a new empty library for now")
            primary: true
            onClicked: {
                root.close()
                root.continued()
            }
        }
    ]
}
