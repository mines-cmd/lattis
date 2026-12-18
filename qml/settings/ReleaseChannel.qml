pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// An emulator Lattis installed as an AppImage: which releases its update check looks at. `row` is the EmulatorRow.
Section {
    id: channel

    required property var row

    readonly property var info: row.installInfo
    readonly property bool prereleases: info?.prereleases ?? false
    readonly property bool nightlies: info?.nightlies ?? false

    visible: row.byApp && info?.route === "appimage"
    Layout.preferredWidth: -1
    title: qsTr("Release channel")
    note: qsTr("Which releases Lattis looks at when it checks for updates.")

    component Line: RowLayout {
        id: line

        property alias label: name.text
        property alias note: noteLabel.text
        default property alias controls: controlRow.data

        Layout.fillWidth: true
        Layout.margins: Theme.settingsWindow.rowPadding
        spacing: Theme.layout.spacing * 1.5

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Label {
                id: name
                Layout.fillWidth: true
                color: Theme.controls.labelColor
                font.pixelSize: Theme.controls.labelFontSize
                elide: Text.ElideRight
            }
            Label {
                id: noteLabel
                Layout.fillWidth: true
                color: Theme.controls.descriptionColor
                font.pixelSize: Theme.controls.descriptionFontSize
                wrapMode: Text.WordWrap
            }
        }
        RowLayout {
            id: controlRow
        }
    }

    Line {
        label: qsTr("Include pre-releases")
        note: qsTr("Betas and release candidates, as well as stable releases.")

        SettingsSwitch {
            checked: channel.prereleases
            onToggled: Installer.setChannel(channel.row.emulator.id, checked, channel.nightlies && checked)
        }
    }
    SettingsDivider {}
    Line {
        opacity: channel.prereleases ? 1 : Theme.settingsWindow.installChannelDisabledOpacity
        label: qsTr("Include nightly builds")
        note: qsTr("Rolling builds that are replaced as the project changes.")

        SettingsSwitch {
            enabled: channel.prereleases
            checked: channel.prereleases && channel.nightlies
            onToggled: Installer.setChannel(channel.row.emulator.id, channel.prereleases, checked)
        }
    }
    Label {
        visible: !channel.prereleases && (channel.info?.installedPrerelease ?? false)
        Layout.fillWidth: true
        Layout.margins: Theme.settingsWindow.rowPadding
        Layout.topMargin: 0
        text: qsTr("You have a pre-release installed. Lattis won't go back to an older stable build; "
                   + "it will offer the next stable release when there is one.")
        color: Theme.controls.descriptionColor
        font.pixelSize: Theme.controls.descriptionFontSize
        wrapMode: Text.WordWrap
    }
}
