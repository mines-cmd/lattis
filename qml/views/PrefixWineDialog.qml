pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    // What Library.checkPrefix() said about the folder picked.
    property var found: ({})
    property string target
    property bool adding: false

    signal chosen(var found, string kind)

    function choose(kind) {
        close()
        chosen(found, kind)
    }

    carded: false
    scrim: false
    title: qsTr("This is a Wine prefix")

    onOpened: copyButton.forceActiveFocus()

    DialogPathHint {
        indented: false
        textFormat: Text.PlainText
        text: root.found.folder ?? ""
    }

    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.labelColor
        text: qsTr("Proton upgrades it at the first launch, and it may then stop working with the Wine that made it.")
    }

    ChoiceList {
        choices: [
            { name: qsTr("Use a copy (recommended):"),
              text: (root.adding ? qsTr("copied to %1 when you add the game. The original isn't touched.")
                                 : qsTr("copied to %1 when you save. The original isn't touched.")).arg(root.target) },
            { name: qsTr("Use it as it is:"),
              text: qsTr("Proton changes this folder. Lattis adds a pfx link to it.") }
        ]
    }

    DialogHint {
        indented: false
        visible: (root.found.linkUser ?? "") !== ""
        textFormat: Text.PlainText
        text: qsTr("Your saves are kept either way: Proton looks in users/steamuser, which Lattis links to users/%1.")
                  .arg(root.found.linkUser ?? "")
    }

    footer: [
        SettingsButton {
            text: qsTr("Cancel")
            onClicked: root.close()
        },
        SettingsButton {
            text: qsTr("Use it as it is")
            onClicked: root.choose("asis")
        },
        SettingsButton {
            id: copyButton
            text: qsTr("Use a copy")
            primary: true
            onClicked: root.choose("copy")
        }
    ]
}
