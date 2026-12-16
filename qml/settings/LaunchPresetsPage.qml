pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
SettingsPage {
    id: root

    readonly property string description: qsTr("What each adds to a game's launch options. "
                                               + "Which ones new games start with is set on the Steam, Proton and Heroic pages.")

    signal message(string text, var link)

    readonly property var steam: Library.steam
    readonly property real dividerGap: Math.max(0, Theme.settingsWindow.cardPadding + Theme.settingsWindow.rowPadding
                                                 - Theme.layout.spacing)
    readonly property var platforms: [
        { id: "steam", name: qsTr("Steam"), icon: Icons.steam },
        { id: "proton", name: qsTr("Proton"), icon: Icons.goblet },
        { id: "epic", name: qsTr("Epic"), icon: Icons.heroic },
        { id: "linux", name: qsTr("Linux"), icon: Icons.forPlatform("linux") }
    ]

    // How many games of each platform there are and have each preset on; asked of the library while the page shows,
    // since it reads each Epic game's settings.
    property var usage: ({ totals: {}, on: {} })

    function refresh() {
        if (visible)
            usage = Library.presetUsage()
    }

    function totalOf(platform) {
        return usage.totals[platform] ?? 0
    }

    function onOf(preset, platform) {
        return usage.on[preset]?.[platform] ?? 0
    }

    function usesOf(preset) {
        return platforms.reduce((sum, p) => sum + onOf(preset, p.id), 0)
    }

    Component.onCompleted: Qt.callLater(refresh)
    onVisibleChanged: Qt.callLater(refresh)

    Connections {
        target: Library
        function onSteamChanged() { Qt.callLater(root.refresh) }
        function onGamesChanged() { Qt.callLater(root.refresh) }
    }

    function reveal(item) {
        if (item === "linux")
            Qt.callLater(() => root.flickable.contentY = Math.max(0, root.flickable.contentHeight - root.flickable.height))
        else if (item === "preset_new")
            Qt.callLater(openPresetEditor, null)
        else if (item === "preset_edit")
            Qt.callLater(() => openPresetEditor(steam.presets[0]))
        else if (item.startsWith("games:"))
            Qt.callLater(() => {
                usage = Library.presetUsage();
                (rows.itemAt(0) as PresetRow)?.openGames(item.slice(6))
            })
        else if (item.startsWith("menu"))
            Qt.callLater(() => (rows.itemAt(Number(item.slice(5)) || 0) as PresetRow)?.openMenu())
    }

    function openPresetEditor(preset) {
        presetEditor.active = true
        if (preset)
            (presetEditor.item as SteamPresetDialog).openEdit(preset)
        else
            (presetEditor.item as SteamPresetDialog).openNew()
    }

    function openPresetGames(preset, platform, anchor) {
        presetGames.active = true
        const popup = presetGames.item as PresetGamesPopup
        if (popup.opened) {
            const same = popup.anchor === anchor
            popup.close()
            if (same)
                return
        }
        popup.openFor(preset, platform, anchor)
    }

    function openPresetRemove(preset) {
        presetRemove.active = true
        (presetRemove.item as SteamPresetRemoveDialog).openFor(preset, usesOf(preset.id))
    }

    extras: [
        Loader {
            id: presetEditor
            active: false
            sourceComponent: SteamPresetDialog {
                onSaved: text => root.message(text, null)
            }
        },
        Loader {
            id: presetGames
            active: false
            sourceComponent: PresetGamesPopup {
                onChanged: root.refresh()
                onFailed: error => root.errorText = error
            }
        },
        Loader {
            id: presetRemove
            active: false
            sourceComponent: SteamPresetRemoveDialog {
                onRemoved: text => root.message(text, null)
                onFailed: error => root.errorText = error
            }
        }
    ]

    component PresetRow: ColumnLayout {
        id: preset

        required property var modelData
        required property int index

        function openGames(platform) {
            const chip = chips.itemAt(root.platforms.findIndex(p => p.id === platform)) as PresetPlatformChip
            if (chip && root.totalOf(platform) > 0)
                root.openPresetGames(modelData, platform, chip)
        }

        function openMenu() {
            moreButton.clicked()
        }

        Layout.fillWidth: true
        spacing: 0

        SettingsDivider {
            outset: true
            visible: preset.index > 0 && Theme.settingsWindow.rowDividers
            Layout.topMargin: root.dividerGap
            Layout.bottomMargin: root.dividerGap + Theme.layout.spacing - parent.spacing
        }

        RowLayout {
            id: presetRow
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: Theme.layout.spacingSmall

                RowLayout {
                    id: nameRow
                    Layout.fillWidth: true
                    spacing: Theme.layout.spacing

                    PlainLabel {
                        text: preset.modelData.name
                        color: Theme.controls.labelColor
                        font.pixelSize: Theme.controls.labelFontSize
                        font.weight: Theme.font.strongWeight
                        elide: Text.ElideRight
                    }
                    PresetCommandTag {
                        Layout.fillWidth: false
                        adds: preset.modelData.adds
                    }
                    Item { Layout.fillWidth: true }
                }
                SettingsNote {
                    visible: preset.modelData.note !== ""
                    Layout.fillWidth: true
                    text: preset.modelData.note
                    textFormat: Text.PlainText
                }
                Flow {
                    Layout.fillWidth: true
                    Layout.topMargin: Theme.layout.spacing
                    // A chip's own padding hangs left of the name, so the text of a quiet one lines up under it.
                    Layout.leftMargin: -Theme.layout.spacing
                    spacing: Theme.layout.spacingSmall

                    Repeater {
                        id: chips
                        model: root.platforms
                        PresetPlatformChip {
                            id: chip
                            required property var modelData
                            visible: root.totalOf(modelData.id) > 0
                            iconPath: modelData.icon
                            name: modelData.name
                            on: root.onOf(preset.modelData.id, modelData.id)
                            total: root.totalOf(modelData.id)
                            opened: (presetGames.item as PresetGamesPopup)?.opened === true
                                    && (presetGames.item as PresetGamesPopup).anchor === chip
                            onClicked: root.openPresetGames(preset.modelData, modelData.id, chip)
                        }
                    }
                }
            }

            Rectangle {
                visible: !preset.modelData.builtIn
                Layout.alignment: Qt.AlignTop
                Layout.topMargin: (nameRow.height - height) / 2
                implicitWidth: ownText.implicitWidth + 2 * Theme.layout.spacing
                implicitHeight: ownText.implicitHeight + Theme.layout.spacingSmall
                radius: height / 2
                color: Qt.alpha(Theme.controls.ownTagBackground, Theme.controls.ownTagOpacity)

                Label {
                    id: ownText
                    anchors.centerIn: parent
                    text: qsTr("yours")
                    color: Theme.controls.ownTagText
                    font.pixelSize: Theme.controls.descriptionFontSize
                }
            }

            ListButton {
                id: moreButton
                Layout.alignment: Qt.AlignTop
                // Centered on the name's line, not hung from the row's top.
                Layout.topMargin: (nameRow.height - height) / 2
                iconPath: Icons.more
                tip: qsTr("More")
                onClicked: {
                    // From the row, not the button: it is still shrunk by its press when the click lands.
                    const at = moreButton.parent.mapToItem(presetRow, moreButton.x + moreButton.width, moreButton.y + moreButton.height)
                    presetMenu.rightEdge = at.x
                    presetMenu.toggle(presetRow, at.x - presetMenu.width, at.y + 2)
                }
            }
            SettingsMenu {
                id: presetMenu
                pops: true
                popDirection: "below"
                textColor: Theme.menu.rowMenuText
                property real rightEdge
                // Its entries are measured once it opens, so the width at the click can be short.
                onWidthChanged: if (visible) x = rightEdge - width

                SettingsMenuItem {
                    text: qsTr("Edit…")
                    onTriggered: root.openPresetEditor(preset.modelData)
                }
                SettingsMenuSeparator { visible: !preset.modelData.builtIn || preset.modelData.changed }
                SettingsMenuItem {
                    want: !preset.modelData.builtIn
                    danger: true
                    text: qsTr("Delete…")
                    onTriggered: root.openPresetRemove(preset.modelData)
                }
                SettingsMenuItem {
                    want: preset.modelData.builtIn && preset.modelData.changed
                    text: qsTr("Back to the built-in version")
                    onTriggered: root.openPresetRemove(preset.modelData)
                }
            }
        }
    }

    SettingsSectionHeader { text: qsTr("Presets") }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Shared by every platform. Editing one changes it in every game that has it on.")
    }
    SettingsCard {
        Repeater {
            id: rows
            model: root.steam.presets
            PresetRow {}
        }
        SettingsDivider {
            outset: true
            visible: Theme.settingsWindow.rowDividers
            Layout.topMargin: root.dividerGap
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: root.dividerGap
            spacing: Theme.layout.spacing
            Item { Layout.fillWidth: true }
            SettingsButton {
                text: qsTr("New preset")
                iconPath: Icons.add
                onClicked: root.openPresetEditor(null)
            }
        }
    }

    SettingsSectionHeader { text: qsTr("New Linux games") }
    SettingsNote {
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Ticked ones start on in new Linux and Flatpak games. Steam, Proton and Epic games have theirs on their own pages.")
    }
    SettingsCard {
        Repeater {
            model: root.steam.presets
            PresetDefaultRow {
                required property var modelData
                Layout.fillWidth: true
                entry: modelData
                key: "default_linux_presets"
                onFailed: error => root.errorText = error
            }
        }
    }
}
