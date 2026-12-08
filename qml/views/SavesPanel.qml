pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
ColumnLayout {
    id: root

    property var game: ({})
    property bool noSaves: false
    readonly property var saves: GameSaves.state.requested === game.id ? GameSaves.state : ({})
    readonly property var backups: saves.backups ?? []
    readonly property var paths: saves.paths ?? []
    readonly property bool matched: (saves.matched ?? "") !== ""
    readonly property bool fallback: saves.fallback ?? false
    readonly property string emulator: saves.emulator ?? ""
    readonly property bool restoring: Backups.importing
    readonly property int keep: saves.keep ?? 0
    readonly property bool empty: !fallback && paths.length === 0 && backups.length === 0

    signal undoOffered(string text, var link)
    signal failed(string title, string error)
    signal chooseRequested()
    signal chooseFolderRequested()

    function restore(archive) {
        const error = Backups.restoreGameSaves(archive)
        if (error !== "")
            failed(qsTr("Couldn't restore the backup"), error)
    }

    function rename(archive, name) {
        const error = GameSaves.rename(game.id, archive, name)
        if (error !== "")
            failed(qsTr("Couldn't rename the backup"), error)
    }

    Layout.fillWidth: true
    spacing: Theme.gameEditor.rowSpacing

    Connections {
        target: Backups
        function onImportFinished(kind, error) {
            if (kind === "game-saves" && error === "")
                GameSaves.load(root.game.id)
        }
    }

    ColumnLayout {
        id: emptyState

        // The buttons fade rather than leave, and the text slides to the middle of the room they
        // keep: the card mustn't change height while the no-saves switch under it is clicked.
        readonly property bool buttonsHidden: root.noSaves && emptyButtons.visible
        property real textShift: buttonsHidden ? (emptyButtons.implicitHeight + spacing) / 2 : 0
        Behavior on textShift { enabled: Motion.on; MotionNumber { speed: "normal" } }

        visible: root.empty
        Layout.fillWidth: true
        Layout.topMargin: Theme.gameEditor.rowSpacing
        Layout.bottomMargin: Theme.gameEditor.rowSpacing
        spacing: Theme.gameEditor.rowSpacing

        Icon {
            transform: Translate { y: emptyState.textShift }
            Layout.alignment: Qt.AlignHCenter
            path: root.noSaves ? Icons.check : Icons.save2Line
            size: Theme.controls.iconSize
            color: Theme.gameEditor.hintColor
        }
        Label {
            transform: Translate { y: emptyState.textShift }
            Layout.alignment: Qt.AlignHCenter
            text: root.noSaves ? qsTr("No saves to back up") : qsTr("No saves found")
            color: Theme.gameEditor.labelColor
        }
        Label {
            transform: Translate { y: emptyState.textShift }
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            color: Theme.gameEditor.hintColor
            font.pixelSize: Theme.gameEditor.hintFontSize
            text: root.noSaves ? qsTr("Marked as having none, in Backup options below.")
                : root.emulator !== "" ? qsTr("%1 hasn't made any saves on this computer yet.").arg(root.emulator)
                : (root.saves.notCovered ?? "") !== "" ? qsTr("%1 Add a save location to back one up.").arg(root.saves.notCovered)
                : root.saves.match === "epic" ? qsTr("Epic's save folder for this game doesn't exist on this computer yet. Add a save location to back up another one.")
                : root.matched ? qsTr("None of its save files exist on this computer yet. Pick another game from the Ludusavi list, or add a save location.")
                : qsTr("Pick this game from the Ludusavi list, or add a save location.")
        }
        RowLayout {
            id: emptyButtons
            visible: root.emulator === ""
            enabled: !root.noSaves
            opacity: root.noSaves ? 0 : 1
            Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
            Layout.alignment: Qt.AlignHCenter
            spacing: Theme.layout.spacing

            SettingsButton {
                text: qsTr("Change match")
                visible: root.saves.hasManifest ?? false
                tip: qsTr("Choose which game in the Ludusavi list this one's saves are taken from")
                onClicked: root.chooseRequested()
            }
            SettingsButton {
                text: qsTr("Add folder")
                onClicked: root.chooseFolderRequested()
            }
        }
    }
    EditorField {
        visible: !root.empty
        heading: true
        label: qsTr("Backups")
        help: qsTr("Keeps the last %1 backups in %2. A backup with a name is always kept. Backing up, "
                   + "renaming, deleting and restoring happen at once, and Cancel doesn't undo them. "
                   + "Mod manager links wait for Save.").arg(root.keep).arg(root.saves.folder ?? "")
        actions: Row {
            spacing: Theme.layout.spacing

            SettingsButton {
                iconPath: Icons.folderOpenLine
                flat: true
                visible: (root.saves.folder ?? "") !== ""
                tip: qsTr("Open the backups folder")
                onClicked: {
                    const error = GameRunner.openPath(root.saves.folder)
                    if (error !== "")
                        root.failed(qsTr("Couldn't open the folder"), error)
                }
            }
            SettingsButton {
                text: GameSaves.working ? qsTr("Backing up") : qsTr("Back up now")
                enabled: root.paths.length > 0 && !GameSaves.working
                onClicked: GameSaves.backUpNow(root.game.id)
            }
        }
    }
    Label {
        visible: root.emulator !== "" && !root.empty
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.hintColor
        font.pixelSize: Theme.gameEditor.hintFontSize
        text: qsTr("A game's own saves can't be told apart, so the backup takes all of %1's save folders. Every game it runs shares these backups.").arg(root.emulator)
    }
    Label {
        visible: root.fallback
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.hintColor
        font.pixelSize: Theme.gameEditor.hintFontSize
        text: qsTr("No save folders are known for this game, so its whole Proton prefix is backed up, without Proton's own files.")
    }
    PlainLabel {
        visible: root.fallback && text !== ""
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.hintColor
        font.pixelSize: Theme.gameEditor.hintFontSize
        text: root.saves.leftOut ?? ""
    }

    Label {
        visible: GameSaves.working || GameSaves.message !== ""
        Layout.fillWidth: true
        text: GameSaves.working ? qsTr("Backing up") : GameSaves.message
        color: Theme.gameEditor.hintColor
        font.pixelSize: Theme.gameEditor.hintFontSize
        elide: Text.ElideRight
    }

    Label {
        visible: root.backups.length === 0 && (root.paths.length > 0 || root.fallback)
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: qsTr("No backups yet. Back up now, or one is made when the game closes.")
        color: Theme.gameEditor.hintColor
    }

    Rectangle {
        visible: root.backups.length > 0
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(list.contentHeight, 4 * (Theme.controls.buttonHeight + 2 * Theme.gameEditor.rowSpacing))
        radius: Theme.controls.inputRadius
        color: Theme.gameEditor.background
        border.color: Theme.gameEditor.cardBorder
        border.width: Theme.gameEditor.cardBorderWidth
        clip: true

        ListView {
            id: list
            anchors.fill: parent
            spacing: 0
            clip: true
            model: root.backups
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: SettingsScrollBar {}

            delegate: Item {
                id: backupRow
                required property var modelData
                required property int index
                width: ListView.view.width
                implicitHeight: rowContent.implicitHeight + 2 * Theme.gameEditor.rowSpacing
                height: implicitHeight

                property bool renaming: false
                property bool confirming: false
                readonly property bool named: modelData.name !== ""

                Rectangle {
                    visible: backupRow.index > 0
                    width: parent.width
                    height: 1
                    color: Theme.settingsWindow.rowDivider
                }
                RowLayout {
                    id: rowContent
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: Theme.gameEditor.cardPadding
                    anchors.rightMargin: Theme.gameEditor.cardPadding
                    spacing: Theme.layout.spacing

                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: !backupRow.renaming && !backupRow.confirming
                        spacing: 0

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: Theme.layout.spacing

                            PlainLabel {
                                Layout.maximumWidth: backupRow.width / 2
                                text: backupRow.named ? backupRow.modelData.name : backupRow.modelData.when
                                color: Theme.palette.text
                                elide: Text.ElideRight
                            }
                            Icon {
                                visible: backupRow.named
                                path: Icons.save2Line
                                size: Theme.controls.iconSize
                                color: Theme.gameEditor.hintColor
                                ToolTip.visible: pinHover.hovered
                                ToolTip.delay: Theme.tooltip.delay
                                ToolTip.text: qsTr("A backup with a name is always kept")
                                HoverHandler { id: pinHover }
                            }
                            Item { Layout.fillWidth: true }
                        }
                        Label {
                            Layout.fillWidth: true
                            text: backupRow.named ? qsTr("%1 · %2").arg(backupRow.modelData.when).arg(backupRow.modelData.size)
                                : backupRow.modelData.size
                            color: Theme.gameEditor.hintColor
                            font.pixelSize: Theme.gameEditor.hintFontSize
                            elide: Text.ElideRight
                        }
                    }
                    SettingsTextField {
                        id: nameField
                        visible: backupRow.renaming
                        Layout.fillWidth: true
                        placeholderText: qsTr("Name")
                        text: backupRow.modelData.name
                        onVisibleChanged: if (visible) forceActiveFocus()
                        onAccepted: backupRow.renaming = false
                        Keys.onEscapePressed: event => {
                            text = backupRow.modelData.name
                            backupRow.renaming = false
                            event.accepted = true
                        }
                        onActiveFocusChanged: if (!activeFocus && backupRow.renaming) backupRow.renaming = false
                        onEditingFinished: {
                            if (text.trim() !== backupRow.modelData.name)
                                root.rename(backupRow.modelData.path, text)
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        visible: backupRow.confirming
                        spacing: 0

                        Label {
                            text: qsTr("Replace your current saves?")
                            color: Theme.gameEditor.labelColor
                        }
                        Label {
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: qsTr("They're moved aside next to where they are first.")
                            color: Theme.gameEditor.hintColor
                            font.pixelSize: Theme.gameEditor.hintFontSize
                        }
                        Label {
                            visible: root.saves.cloudSync ?? false
                            Layout.fillWidth: true
                            wrapMode: Text.WordWrap
                            text: qsTr("Heroic syncs this game's saves with Epic; turn sync off in Heroic first or it may overwrite this.")
                            color: Theme.gameEditor.hintColor
                            font.pixelSize: Theme.gameEditor.hintFontSize
                        }
                    }
                    SettingsButton {
                        visible: !backupRow.confirming && !backupRow.renaming
                        iconPath: Icons.editLine
                        flat: true
                        tip: qsTr("Rename")
                        onClicked: backupRow.renaming = true
                    }
                    SettingsButton {
                        visible: !backupRow.confirming && !backupRow.renaming
                        iconPath: Icons.deleteBin6Line
                        flat: true
                        tip: qsTr("Delete")
                        onClicked: {
                            // Held here: the row is gone once the backup is.
                            const panel = root
                            const gameId = root.game.id
                            const path = backupRow.modelData.path
                            const error = GameSaves.remove(gameId, path)
                            if (error !== "") {
                                panel.failed(qsTr("Couldn't delete the backup"), error)
                                return
                            }
                            panel.undoOffered(qsTr("Backup deleted"), {
                                text: qsTr("Undo"),
                                isUndo: true,
                                run: () => {
                                    const problem = GameSaves.undoRemove(gameId, path)
                                    if (problem !== "")
                                        SettingUndo.failed(qsTr("Couldn't undo"), problem)
                                    return problem === ""
                                }
                            })
                        }
                    }
                    SettingsButton {
                        visible: !backupRow.confirming && !backupRow.renaming
                        text: qsTr("Restore")
                        enabled: !root.restoring
                        onClicked: backupRow.confirming = true
                    }
                    SettingsButton {
                        visible: backupRow.confirming
                        text: qsTr("Cancel")
                        flat: true
                        onClicked: backupRow.confirming = false
                    }
                    SettingsButton {
                        visible: backupRow.confirming
                        text: qsTr("Restore")
                        primary: true
                        enabled: !root.restoring
                        onClicked: {
                            backupRow.confirming = false
                            root.restore(backupRow.modelData.path)
                        }
                    }
                }
            }
        }
    }
}
