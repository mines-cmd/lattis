pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Window

// See docs/code/qml.md.
SettingsPage {
    id: root

    readonly property string description: qsTr("Add the programs you mod games with and link the games they mod. "
                                               + "A Windows one runs through Proton, with umu-launcher or else as a Steam shortcut.")

    readonly property var managers: Library.modManagers
    // Managers still in Steam though umu-launcher runs them now.
    readonly property var leftovers: managers.filter(m => m.leftover !== "")
    readonly property bool shown: visible && Window.window?.visible === true
    // Equal space above and below a divider inside a card (ui-guidelines.md, Inside a settings card).
    readonly property real dividerGap: Math.max(0, Theme.settingsWindow.cardPadding + Theme.settingsWindow.rowPadding - Theme.layout.spacing)

    signal message(string text)
    signal failed(string title, string error)

    // The screenshot hook's `mod_managers/add`, `mod_managers/edit` (the first mod manager) or `mod_managers/remove`<n> (the n-th, from 0).
    function reveal(item) {
        if (item === "add")
            dialog.openFor(null, [])
        else if (item === "edit" && managers.length > 0)
            dialog.openFor(managers[0])
        else if (item.startsWith("remove") && managers.length > 0)
            removeDialog.ask(managers[Math.min(Number(item.substring(6) || 0), managers.length - 1)])
    }

    // Once per visit: dismissed without an answer, it asks again the next time the page is shown.
    property bool asked: false
    onShownChanged: {
        if (shown)
            Qt.callLater(root.askUnanswered)
        else
            asked = false
    }
    Component.onCompleted: Qt.callLater(root.askUnanswered)

    function askUnanswered() {
        if (shown && !asked && !dialog.visible && leftovers.some(m => m.leftover === "ask"))
            askAboutShortcuts()
    }

    function askAboutShortcuts() {
        asked = true
        shortcutsPrompt.active = true
        shortcutsPrompt.item.ask(leftovers.map(m => m.name), GameRunner.steamRunning())
    }

    // The scan that finds umu-launcher may finish while the page is up.
    onLeftoversChanged: Qt.callLater(root.askUnanswered)

    Loader {
        id: shortcutsPrompt
        active: false
        sourceComponent: ModManagerShortcutsPrompt {
            parent: root
            onFailed: (title, error) => root.failed(title, error)
        }
    }

    function open(manager) {
        const missing = GameRunner.missingPrefixGame(manager.id)
        if (missing !== "") {
            failed(qsTr("Couldn't open the mod manager"), GameRunner.missingPrefixMessage(manager.id))
            return
        }
        const err = GameRunner.launchModManager(manager.id)
        if (err !== "")
            failed(qsTr("Couldn't open the mod manager"), err)
        else
            Window.window.visible = false
    }

    ModManagerDialog {
        id: dialog
    }

    ModManagerRemove {
        id: removeDialog
    }

    // Asked of the button's list: its own `visible` is false whenever this row's is.
    toolbarShown: problemsButton.problems.length > 0
    toolbar: [
        Item { Layout.fillWidth: true },
        ProblemsButton {
            id: problemsButton
            sources: ["library"]
            about: "mod-managers"
        }
    ]

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: Theme.settingsWindow.sectionSpacing / 2
        Layout.bottomMargin: Theme.layout.spacing
        spacing: Theme.layout.spacing

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            SettingsGroupHeading {
                Layout.fillWidth: true
                text: qsTr("Mod managers")
            }
            SettingsNote {
                Layout.fillWidth: true
                text: qsTr("Open them from the games they mod. They never count as games.")
            }
        }
        SettingsButton {
            Layout.alignment: Qt.AlignVCenter
            text: qsTr("Add mod manager")
            iconPath: Icons.add
            onClicked: dialog.openFor(null, [])
        }
    }

    DialogCallout {
        shown: root.leftovers.length > 0
        visible: shown || opacity > 0
        kind: "warning"
        lead: root.leftovers.length === 1 ? qsTr("1 manager still has a Steam shortcut.")
                                          : qsTr("%1 managers still have Steam shortcuts.").arg(root.leftovers.length)
        text: qsTr("umu-launcher runs them now, so Steam doesn't need them. Their prefixes are kept.")

        SettingsButton {
            Layout.alignment: Qt.AlignVCenter
            text: qsTr("Remove from Steam")
            onClicked: root.askAboutShortcuts()
        }
    }

    SettingsCard {
        visible: root.managers.length === 0

        Icon {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: root.dividerGap
            path: Icons.puzzle
            size: Theme.controls.iconSize * 2
            color: Theme.controls.descriptionColor
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("No mod managers yet")
            color: Theme.controls.labelColor
            font.pixelSize: Theme.font.headingSize
            font.weight: Theme.font.strongWeight
        }
        Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: true
            Layout.maximumWidth: 6 * Theme.settingsWindow.pickerWidth / 10
            Layout.bottomMargin: root.dividerGap
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: qsTr("Point Lattis at a mod manager that's already on your disk, such as Mod Organizer 2, Vortex or Fluffy Mod Manager, and link the games it mods.")
            color: Theme.controls.descriptionColor
            font.pixelSize: Theme.controls.descriptionFontSize
        }

        SettingsDivider {
            outset: true
            visible: Theme.settingsWindow.rowDividers
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: root.dividerGap
            spacing: Theme.layout.spacing

            Repeater {
                model: [
                    { title: qsTr("1 · Add it"), text: qsTr("Pick its program: a .exe, an AppImage, a script or a Flatpak.") },
                    { title: qsTr("2 · Link games"), text: qsTr("Tick the Steam, Epic, Windows and Linux games it serves.") },
                    { title: qsTr("3 · Open it from the game"), text: qsTr("The game's page gets an Open button for it.") }
                ]

                Rectangle {
                    id: step
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.fillHeight: true
                    implicitHeight: stepText.implicitHeight + 2 * Theme.layout.spacing
                    radius: Theme.radius.small
                    color: Theme.controls.inputBackground

                    ColumnLayout {
                        id: stepText
                        anchors.fill: parent
                        anchors.margins: Theme.layout.spacing
                        spacing: Theme.layout.spacingSmall

                        PlainLabel {
                            text: step.modelData.title
                            color: Theme.controls.labelColor
                            font.pixelSize: Theme.controls.labelFontSize
                            font.weight: Theme.font.strongWeight
                        }
                        PlainLabel {
                            Layout.fillWidth: true
                            text: step.modelData.text
                            wrapMode: Text.WordWrap
                            color: Theme.controls.descriptionColor
                            font.pixelSize: Theme.controls.descriptionFontSize
                        }
                        Item { Layout.fillHeight: true }
                    }
                }
            }
        }
    }

    RowCard {
        visible: root.managers.length > 0

        Repeater {
            model: root.managers

            Item {
                id: row
                required property var modelData
                required property int index
                readonly property string updateKey: "mod-manager:" + modelData.id
                readonly property var info: Installer.games[updateKey]
                readonly property string version: info?.version ?? ""
                readonly property string updateVersion: info?.updateVersion ?? ""
                readonly property bool skipped: updateVersion !== "" && (info?.skipped ?? false)
                readonly property string jobState: info?.state ?? "idle"
                readonly property bool updating: ["downloading", "extracting", "installing"].includes(jobState)
                readonly property bool running: GameRunner.runningManagers.includes(modelData.id)
                readonly property bool starting: GameRunner.starting.includes(updateKey)
                readonly property bool missingFromSteam: modelData.runner === "steam" && !modelData.inSteam
                readonly property bool updatable: info !== undefined || modelData.exe.toLowerCase().endsWith(".appimage")
                readonly property string folder: {
                    const path = PathInput.check(modelData.exe, "file", true).path ?? ""
                    return path.startsWith("/") ? path.substring(0, path.lastIndexOf("/")) : ""
                }
                readonly property string kind: !modelData.proton ? qsTr("Native")
                    : modelData.runner === "umu" ? qsTr("Proton · %1 · umu-launcher").arg(modelData.protonName)
                    : modelData.runner === "steam" ? qsTr("Proton · %1 · Steam").arg(modelData.protonName)
                    : qsTr("Proton · %1").arg(modelData.protonName)
                readonly property var shownGames: modelData.games.slice(0, 2)
                readonly property int moreGames: modelData.games.length - shownGames.length

                Layout.fillWidth: true
                implicitHeight: Math.max(Theme.controls.inputHeight, lines.implicitHeight + 2 * Theme.layout.spacing)

                ListRow {
                    anchors.fill: parent
                    last: row.index === root.managers.length - 1

                    Item {
                        readonly property real side: Theme.controls.iconSize * 1.4
                        Layout.preferredWidth: side
                        Layout.preferredHeight: side

                        Image {
                            anchors.fill: parent
                            visible: status === Image.Ready
                            source: row.modelData.icon
                            sourceSize.width: parent.side * 2
                            sourceSize.height: parent.side * 2
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                            mipmap: true
                        }
                        Icon {
                            anchors.centerIn: parent
                            visible: row.modelData.icon === ""
                            path: Icons.puzzle
                            size: parent.side
                            color: Theme.controls.descriptionColor
                        }
                    }
                    ColumnLayout {
                        id: lines
                        Layout.fillWidth: true
                        spacing: 2

                        RowLayout {
                            spacing: Theme.controls.controlSpacing
                            PlainLabel {
                                text: row.modelData.name
                                color: Theme.controls.labelColor
                                font.pixelSize: Theme.controls.labelFontSize
                                elide: Text.ElideRight
                            }
                            Label {
                                visible: row.version !== ""
                                text: row.version
                                color: Theme.controls.descriptionColor
                                font.family: Theme.font.monoFamily
                                font.pixelSize: Theme.settingsWindow.markerFontSize
                            }
                            StatusPill {
                                visible: row.updateVersion !== "" && !row.skipped && !row.updating
                                text: qsTr("Update %1").arg(row.updateVersion)
                                tint: Theme.settingsWindow.installFound
                            }
                            StatusPill {
                                visible: row.skipped
                                text: qsTr("Update skipped")
                                tint: Theme.controls.descriptionColor
                            }
                            StatusPill {
                                visible: row.updating
                                text: (row.info?.progress ?? -1) >= 0 && row.jobState === "downloading"
                                      ? qsTr("Updating · %1%").arg(Math.round(row.info.progress * 100)) : qsTr("Updating")
                                tint: Theme.settingsWindow.installFound
                            }
                            StatusPill {
                                visible: row.running
                                text: qsTr("Running")
                                tint: Theme.settingsWindow.installFound
                            }
                            StatusPill {
                                readonly property string state: row.starting ? qsTr("Downloading Proton…")
                                    : row.modelData.runner === "none" ? qsTr("Install umu-launcher")
                                    : row.missingFromSteam ? qsTr("Not in Steam") : ""
                                visible: text !== ""
                                text: state
                                tint: Theme.settingsWindow.installMissing
                            }
                            StatusPill {
                                visible: row.modelData.pendingEdits && !row.running
                                text: qsTr("Waiting for Steam to close")
                                tint: Theme.gameEditor.calloutWarningColor
                            }
                        }
                        Flow {
                            Layout.fillWidth: true
                            spacing: Theme.layout.spacingSmall

                            Label {
                                text: row.kind + " ·"
                                color: Theme.controls.descriptionColor
                                font.pixelSize: Theme.controls.descriptionFontSize
                            }
                            Label {
                                visible: row.modelData.games.length === 0
                                text: qsTr("No games")
                                color: Theme.controls.descriptionColor
                                font.pixelSize: Theme.controls.descriptionFontSize
                            }
                            Repeater {
                                model: row.shownGames
                                PlainLabel {
                                    required property var modelData
                                    required property int index
                                    text: (modelData.missing ? qsTr("%1 (missing)").arg(modelData.title) : modelData.title)
                                          + (index < row.shownGames.length - 1 || row.moreGames > 0 ? "," : "")
                                    color: modelData.missing ? Theme.settingsWindow.installMissing
                                                             : Theme.controls.descriptionColor
                                    font.pixelSize: Theme.controls.descriptionFontSize
                                }
                            }
                            Label {
                                visible: row.moreGames > 0
                                text: qsTr("and %1 more").arg(row.moreGames)
                                color: Theme.controls.descriptionColor
                                font.pixelSize: Theme.controls.descriptionFontSize
                            }
                            Label {
                                visible: row.modelData.sharedGame !== ""
                                text: qsTr("· Runs in %1's prefix").arg(row.modelData.sharedGame)
                                color: Theme.controls.descriptionColor
                                font.pixelSize: Theme.controls.descriptionFontSize
                            }
                        }
                    }

                    SettingsButton {
                        visible: row.missingFromSteam
                        text: qsTr("Locate")
                        tip: qsTr("Add its shortcut back to Steam")
                        onClicked: {
                            const err = Library.setModManagerValue(row.modelData.id, "in_steam", "")
                            if (err !== "")
                                root.failed(qsTr("Couldn't add the shortcut to Steam"), err)
                        }
                    }
                    SettingsButton {
                        visible: row.updateVersion !== "" && !row.running && !row.updating
                        primary: true
                        text: row.skipped ? qsTr("Update anyway") : qsTr("Update")
                        tip: qsTr("Downloads the new AppImage over this one; the old file goes to the trash")
                        onClicked: Installer.updateGame(row.updateKey)
                    }
                    SettingsButton {
                        visible: row.running
                        text: qsTr("Force close")
                        onClicked: {
                            const err = GameRunner.forceCloseModManager(row.modelData.id)
                            if (err !== "")
                                root.failed(qsTr("Couldn't force close the mod manager"), err)
                        }
                    }
                    SettingsButton {
                        visible: !row.running
                        text: qsTr("Open")
                        onClicked: root.open(row.modelData)
                    }
                    SettingsButton {
                        id: moreButton
                        implicitHeight: Theme.controls.buttonHeight
                        leftPadding: Theme.layout.spacing
                        rightPadding: Theme.layout.spacing
                        iconPath: Icons.more
                        tip: qsTr("More")
                        onClicked: {
                            // From the row, not the button: it is still shrunk by its press when the click lands.
                            const at = moreButton.parent.mapToItem(row, moreButton.x + moreButton.width, moreButton.y + moreButton.height)
                            rowMenu.rightEdge = at.x
                            rowMenu.toggle(row, at.x - rowMenu.width, at.y + 2)
                        }
                    }
                }

                SettingsMenu {
                    id: rowMenu
                    pops: true
                    popDirection: "below"
                    textColor: Theme.menu.rowMenuText
                    property real rightEdge
                    // Its entries are measured once it opens, so the width at the click can be short.
                    onWidthChanged: if (visible) x = rightEdge - width

                    SettingsMenuItem {
                        text: qsTr("Edit…")
                        onTriggered: dialog.openFor(row.modelData)
                    }
                    SettingsMenuItem {
                        want: row.updatable
                        text: qsTr("Check for updates")
                        onTriggered: Installer.checkGame(row.updateKey)
                    }
                    SettingsMenuItem {
                        want: row.updateVersion !== ""
                        text: row.skipped ? qsTr("Unskip this version") : qsTr("Skip this version")
                        onTriggered: row.skipped ? Installer.unskipUpdate("game:" + row.updateKey)
                                                 : Installer.skipUpdate("game:" + row.updateKey)
                    }
                    SettingsMenuItem {
                        want: row.folder !== ""
                        text: qsTr("Show in folder")
                        onTriggered: {
                            const err = GameRunner.openPath(row.folder)
                            if (err !== "")
                                root.failed(qsTr("Couldn't open the folder"), err)
                        }
                    }
                    SettingsMenuSeparator {}
                    SettingsMenuItem {
                        danger: true
                        text: qsTr("Remove…")
                        onTriggered: removeDialog.ask(row.modelData)
                    }
                }
            }
        }
    }
}
