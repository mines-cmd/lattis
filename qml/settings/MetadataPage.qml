pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
SettingsPage {
    id: root

    readonly property string description: qsTr("Your keys for looking up games' info on IGDB and their art on SteamGridDB.")

    Component.onCompleted: missing.reload()

    signal lookUpMissing()

    // How many games lack something; counted when the page shows, and again when its window
    // comes back (after "Look up missing info").
    BulkLookupModel { id: missing }
    onVisibleChanged: if (visible) missing.reload()
    Connections {
        target: root.Window.window
        function onActiveChanged() {
            if (root.visible && root.Window.window.active)
                missing.reload()
        }
    }

    KeyFields { onSaved: error => root.errorText = error }

    HelpSectionHeader {
        text: qsTr("Missing info")
        description: qsTr("Find the descriptions, years, ratings and art your games don't have yet, on IGDB "
                          + "and SteamGridDB.")
    }
    SettingsCard {
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            ColumnLayout {
                Layout.fillWidth: true
                spacing: Theme.layout.spacing

                RowLayout {
                    spacing: Theme.layout.spacingSmall

                    Icon {
                        visible: missing.missingCount === 0
                        path: Icons.check
                        size: Theme.controls.iconSize
                        color: Theme.settingsWindow.installFound
                    }
                    Label {
                        visible: missing.missingCount > 0
                        text: missing.missingCount
                        color: Theme.controls.labelColor
                        font.pixelSize: Theme.settingsWindow.sectionHeaderFontSize
                        font.weight: Theme.font.strongWeight
                    }
                    Label {
                        text: missing.missingCount === 0 ? qsTr("Every game has its info")
                            : missing.missingCount === 1 ? qsTr("game needs info")
                            : qsTr("games need info")
                        color: Theme.controls.labelColor
                        font.pixelSize: Theme.controls.labelFontSize
                    }
                }
                Flow {
                    visible: missing.missingCount > 0
                    Layout.fillWidth: true
                    spacing: Theme.layout.spacingSmall

                    Repeater {
                        model: [
                            { key: "description", name: qsTr("Description"), tint: Theme.settingsWindow.missingDescription },
                            { key: "year", name: qsTr("Year"), tint: Theme.settingsWindow.missingYear },
                            { key: "rating", name: qsTr("Rating"), tint: Theme.settingsWindow.missingRating },
                            { key: "art", name: qsTr("Art"), tint: Theme.settingsWindow.missingArt },
                        ]
                        delegate: Rectangle {
                            id: missingChip
                            required property var modelData
                            readonly property int count: missing.missingCounts[modelData.key] ?? 0
                            readonly property color tint: modelData.tint

                            visible: count > 0
                            implicitWidth: chipText.implicitWidth + Theme.settingsWindow.sourceTagPadding * 2
                            implicitHeight: chipText.implicitHeight + 2
                            radius: Theme.settingsWindow.sourceTagRadius
                            color: Qt.alpha(tint, Theme.settingsWindow.sourceTagFillOpacity)
                            border.color: tint
                            border.width: Theme.settingsWindow.sourceTagBorderWidth

                            PlainLabel {
                                id: chipText
                                anchors.centerIn: parent
                                text: missingChip.modelData.name + "  " + missingChip.count
                                color: parent.tint
                                font.pixelSize: Theme.settingsWindow.sourceTagFontSize
                            }
                        }
                    }
                }
            }
            SettingsButton {
                Layout.alignment: Qt.AlignTop
                text: qsTr("Look up missing info")
                tip: Actions.tip(qsTr("Choose games to look up, then review what was found"), Actions.keys.look_up_missing)
                onClicked: root.lookUpMissing()
            }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.topMargin: Theme.settingsWindow.rowPadding / 2
            Layout.bottomMargin: Theme.settingsWindow.rowPadding / 2
            implicitHeight: 1
            color: Theme.settingsWindow.rowDivider
        }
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
                    text: qsTr("New ROMs, Steam games and Steam shortcuts are filled in when IGDB has a clear match, with "
                               + "SteamGridDB's first image of each kind of art.")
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

    SettingsNote {
        Layout.fillWidth: true
        Layout.topMargin: Theme.settingsWindow.sectionSpacing
        text: qsTr("Only game titles, platforms and the services' game ids are sent, and only when you click "
                   + "Look up or new games are added. The keys are kept in credentials.toml in your "
                   + "data folder, readable only by you.")
    }
}
