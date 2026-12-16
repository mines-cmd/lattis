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
    readonly property int keep: saves.keep ?? 0
    readonly property bool empty: !fallback && paths.length === 0 && backups.length === 0

    signal undoOffered(string text, var link)
    signal failed(string title, string error)
    signal chooseRequested()
    signal chooseFolderRequested()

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
        readonly property bool buttonsHidden: root.noSaves && root.emulator === ""
        property real textShift: buttonsHidden ? (emptyButtons.implicitHeight + spacing) / 2 : 0
        Behavior on textShift { enabled: Motion.on && emptyState.visible; MotionNumber { speed: "normal" } }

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

    SavesBackupList {
        backups: root.backups
        gameId: root.game.id
        cloudSync: root.saves.cloudSync ?? false
        maxHeight: 4 * (Theme.controls.buttonHeight + 2 * Theme.gameEditor.rowSpacing)
        onFailed: (title, error) => root.failed(title, error)
        onUndoOffered: (text, link) => root.undoOffered(text, link)
    }
}
