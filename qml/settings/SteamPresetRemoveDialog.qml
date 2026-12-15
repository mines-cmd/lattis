pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    carded: false
    title: builtIn ? qsTr("Back to the built-in %1?").arg(name) : qsTr("Delete %1?").arg(name)

    property string presetId
    property string name
    property bool builtIn
    property int games

    signal removed(string text)
    signal failed(string error)

    function openFor(preset) {
        presetId = preset.id
        name = preset.name
        builtIn = preset.builtIn
        games = preset.games
        open()
    }

    function remove() {
        const error = Library.removeSteamPreset(presetId)
        close()
        if (error !== "")
            failed(error)
        else
            removed(builtIn ? qsTr("%1 is the built-in version again").arg(name) : qsTr("Deleted %1").arg(name))
    }

    PlainLabel {
        Layout.fillWidth: true
        text: root.builtIn ? qsTr("Your changes to it go. Launch options keep what they have.")
              : root.games === 0 ? qsTr("No Steam game has it on.")
              : qsTr("It's on in %n Steam game(s). Their launch options keep what it added; only the check box goes.", "", root.games)
        wrapMode: Text.WordWrap
        color: Theme.controls.descriptionColor
    }

    footer: [
        SettingsButton { text: qsTr("Cancel"); onClicked: root.close() },
        SettingsButton {
            danger: !root.builtIn
            primary: root.builtIn
            text: root.builtIn ? qsTr("Go back") : qsTr("Delete")
            onClicked: root.remove()
        }
    ]
}
