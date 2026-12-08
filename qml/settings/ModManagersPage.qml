pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import QtQuick.Window

// See docs/code/qml.md.
SettingsPage {
    id: root

    readonly property string description: qsTr("Mod managers you open from the games they mod. A Windows one runs through Proton, with umu-launcher or else as a Steam shortcut; anything else runs directly. They never count as games.")

    readonly property var managers: Library.modManagers
    // Managers still in Steam though umu-launcher runs them now.
    readonly property var leftovers: managers.filter(m => m.leftover !== "")
    readonly property bool shown: visible && Window.window?.visible === true

    signal message(string text)
    signal failed(string title, string error)

    // The screenshot hook's `mod_managers/add` or `mod_managers/edit` (the first mod manager).
    function reveal(item) {
        if (item === "add")
            dialog.openFor(null, [])
        else if (item === "edit" && managers.length > 0)
            dialog.openFor(managers[0])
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

    toolbar: [
        Item { Layout.fillWidth: true },
        SettingsButton {
            visible: root.leftovers.length > 0
            implicitHeight: Theme.settingsWindow.toolbarHeight
            text: qsTr("Remove from Steam")
            tip: qsTr("Shortcuts umu-launcher makes unneeded")
            onClicked: root.askAboutShortcuts()
        },
        SettingsButton {
            implicitHeight: Theme.settingsWindow.toolbarHeight
            text: qsTr("Add mod manager")
            iconPath: Icons.add
            onClicked: dialog.openFor(null, [])
        },
        ProblemsButton {
            sources: ["library"]
            about: "mod-managers"
        }
    ]

    Label {
        visible: root.managers.length === 0
        Layout.fillWidth: true
        text: qsTr("No mod managers yet. Point Lattis at one that's already on disk, then link the games it mods.")
        color: Theme.controls.descriptionColor
        font.pixelSize: Theme.controls.descriptionFontSize
        wrapMode: Text.WordWrap
    }

    RowCard {
        visible: root.managers.length > 0

        Repeater {
            model: root.managers

            ListRow {
                id: row
                required property var modelData
                required property int index
                readonly property bool running: GameRunner.runningManagers.includes(modelData.id)
                readonly property bool starting: GameRunner.starting.includes("mod-manager:" + modelData.id)
                readonly property bool missingFromSteam: modelData.runner === "steam" && !modelData.inSteam
                readonly property string kind: !modelData.proton ? qsTr("Native")
                    : modelData.runner === "umu" ? qsTr("Proton · %1 · umu-launcher").arg(modelData.protonName)
                    : modelData.runner === "steam" ? qsTr("Proton · %1 · Steam").arg(modelData.protonName)
                    : qsTr("Proton · %1").arg(modelData.protonName)
                readonly property string status: starting ? qsTr("Downloading Proton…")
                    : running ? qsTr("Running")
                    : modelData.runner === "none" ? qsTr("Install umu-launcher")
                    : missingFromSteam ? qsTr("Not in Steam")
                    : modelData.pendingEdits ? qsTr("Waiting for Steam to close") : ""

                last: index === root.managers.length - 1
                implicitHeight: Math.max(Theme.controls.inputHeight, info.implicitHeight + 16)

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
                    id: info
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
                            text: row.kind
                            color: Theme.controls.descriptionColor
                            font.pixelSize: Theme.settingsWindow.markerFontSize
                        }
                        Label {
                            visible: row.status !== ""
                            text: row.status
                            color: row.running ? Theme.settingsWindow.installFound
                                               : Theme.settingsWindow.installMissing
                            font.pixelSize: Theme.settingsWindow.markerFontSize
                        }
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: Theme.layout.spacingSmall
                        Label {
                            visible: row.modelData.games.length === 0
                            text: qsTr("No games")
                            color: Theme.controls.descriptionColor
                            font.pixelSize: Theme.controls.descriptionFontSize
                        }
                        Repeater {
                            model: row.modelData.games
                            PlainLabel {
                                required property var modelData
                                required property int index
                                text: (modelData.missing ? qsTr("%1 (missing)").arg(modelData.title) : modelData.title)
                                      + (index < row.modelData.games.length - 1 ? "," : "")
                                color: modelData.missing ? Theme.settingsWindow.installMissing
                                                         : Theme.controls.descriptionColor
                                font.pixelSize: Theme.controls.descriptionFontSize
                            }
                        }
                    }
                    Label {
                        visible: row.modelData.sharedGame !== ""
                        text: qsTr("Runs in %1's prefix").arg(row.modelData.sharedGame)
                        color: Theme.controls.descriptionColor
                        font.pixelSize: Theme.controls.descriptionFontSize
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
                    text: qsTr("Edit")
                    onClicked: dialog.openFor(row.modelData)
                }
                SettingsButton {
                    danger: true
                    text: qsTr("Remove")
                    onClicked: removeDialog.ask(row.modelData)
                }
            }
        }
    }
}
