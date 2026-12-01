pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
ColumnLayout {
    id: root

    required property var guide

    spacing: Theme.onboarding.spacing

    function testForScreenshot() {
        keyFields.testForScreenshot()
    }

    KeyFields {
        id: keyFields
        panel: true
        spacing: root.spacing
        onSaved: error => {
            if (error !== "")
                root.guide.failed(qsTr("Couldn't save the keys"), error)
        }
    }

    SettingsNote {
        Layout.fillWidth: true
        text: qsTr("Without keys, new games come in with their names only. "
                   + "“Look up missing info” in Settings → Metadata can fill them in later.")
    }

    SettingsCard {
        panel: true
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Label {
                    Layout.fillWidth: true
                    text: qsTr("Look up new games")
                    color: Theme.controls.labelColor
                    font.pixelSize: Theme.controls.labelFontSize
                }
                SettingsNote {
                    Layout.fillWidth: true
                    text: qsTr("New ROMs, Steam games and Steam shortcuts are filled in when IGDB has a clear match, "
                               + "with SteamGridDB's first image of each kind of art.")
                }
                SettingsNote {
                    id: scanError
                    Layout.fillWidth: true
                    visible: text !== ""
                    color: Theme.controls.problemsText
                }
            }
            SettingsSwitch {
                Layout.alignment: Qt.AlignTop
                checked: ScanLookup.enabled
                onToggled: scanError.text = ScanLookup.setEnabled(checked)
            }
        }
    }

    Item { Layout.fillHeight: true }
}
