pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
ColumnLayout {
    id: root

    property var game: ({})
    property bool noSaves: false
    // How many save folders the game has of its own: an emulator game with one backs up only that.
    property int ownFolders: 0
    // The dialog has unsaved changes, which is when the card says that backups don't wait for Save.
    property bool changesPending: false
    readonly property var saves: GameSaves.state.requested === game.id ? GameSaves.state : ({})
    readonly property var backups: saves.backups ?? []
    readonly property var paths: saves.paths ?? []
    readonly property bool matched: (saves.matched ?? "") !== ""
    readonly property bool fallback: saves.fallback ?? false
    readonly property string emulator: saves.emulator ?? ""
    readonly property int keep: saves.keep ?? 0
    readonly property bool empty: !fallback && paths.length === 0 && backups.length === 0
    // Unnamed backups but the newest, the ones Delete older takes.
    readonly property int olderCount: backups.filter((b, i) => i > 0 && b.name === "").length
    readonly property string subtitle: GameSaves.working ? qsTr("Backing up…")
        : GameSaves.message !== "" ? GameSaves.message
        : backups.length === 0 ? qsTr("None yet. Back up now, or one is made when the game closes.")
        : qsTr("Keeps the last %1. A named one is always kept.").arg(keep)

    signal undoOffered(string text, var link)
    signal failed(string title, string error)
    signal chooseRequested()
    signal chooseFolderRequested()

    // Held here: the rows are gone once the backups are.
    function removeMany(older) {
        const id = game.id
        const archives = backups.filter((b, i) => !older || (i > 0 && b.name === "")).map(b => b.path)
        if (archives.length === 0)
            return
        const error = older ? GameSaves.removeOlder(id) : GameSaves.removeAll(id)
        if (error !== "") {
            failed(qsTr("Couldn't delete the backups"), error)
            return
        }
        undoOffered(qsTr("%n backup(s) deleted", "", archives.length), {
            text: qsTr("Undo"),
            isUndo: true,
            run: () => {
                const problem = GameSaves.undoRemoveMany(id, archives)
                if (problem !== "")
                    SettingUndo.failed(qsTr("Couldn't undo"), problem)
                return problem === ""
            }
        })
    }

    Layout.fillWidth: true
    spacing: 0

    Connections {
        target: Backups
        function onImportFinished(kind, error) {
            if (kind === "game-saves" && error === "")
                GameSaves.load(root.game.id)
        }
    }

    DialogCard {
        Layout.fillWidth: true
        implicitHeight: card.implicitHeight + 2 * Theme.gameEditor.cardBorderWidth

        ColumnLayout {
            id: card
            anchors.fill: parent
            anchors.margins: Theme.gameEditor.cardBorderWidth
            spacing: 0

            ColumnLayout {
                id: emptyState

                // The buttons fade rather than leave, and the text slides to the middle of the room they
                // keep: the card mustn't change height while the no-saves switch under it is clicked.
                readonly property bool buttonsHidden: root.noSaves && root.emulator === ""
                property real textShift: buttonsHidden ? (emptyButtons.implicitHeight + 2 * spacing) / 2 : 0
                Behavior on textShift { enabled: Motion.on && emptyState.visible; MotionNumber { speed: "normal" } }

                visible: root.empty
                Layout.fillWidth: true
                Layout.maximumWidth: Number.POSITIVE_INFINITY
                Layout.topMargin: 4 * Theme.layout.spacing
                Layout.bottomMargin: 4 * Theme.layout.spacing
                Layout.leftMargin: 3 * Theme.layout.spacing
                Layout.rightMargin: 3 * Theme.layout.spacing
                spacing: Theme.layout.spacing

                Rectangle {
                    transform: Translate { y: emptyState.textShift }
                    Layout.alignment: Qt.AlignHCenter
                    Layout.bottomMargin: Theme.layout.spacingSmall
                    implicitWidth: Theme.gameEditor.emptyTileSize
                    implicitHeight: Theme.gameEditor.emptyTileSize
                    radius: Theme.gameEditor.emptyTileRadius
                    color: Theme.gameEditor.artPreviewBackground

                    Icon {
                        anchors.centerIn: parent
                        path: root.noSaves ? Icons.check : Icons.archiveLine
                        size: Theme.gameEditor.emptyIconSize
                        color: Theme.gameEditor.hintColor
                    }
                }
                Label {
                    transform: Translate { y: emptyState.textShift }
                    Layout.alignment: Qt.AlignHCenter
                    text: root.noSaves ? qsTr("No saves to back up") : qsTr("No saves found")
                    color: Theme.palette.text
                    font.pixelSize: Theme.gameEditor.cardTitleFontSize
                    font.weight: Theme.font.strongWeight
                }
                Label {
                    transform: Translate { y: emptyState.textShift }
                    Layout.fillWidth: true
                    Layout.maximumWidth: Theme.gameEditor.emptyTextWidth
                    Layout.alignment: Qt.AlignHCenter
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    color: Theme.gameEditor.hintColor
                    text: root.noSaves ? qsTr("Marked as having none, in Options below.")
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
                    Layout.topMargin: Theme.layout.spacing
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

            RowLayout {
                visible: !root.empty
                Layout.fillWidth: true
                Layout.margins: Theme.gameEditor.cardPadding
                spacing: Theme.gameEditor.rowSpacing

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 1

                    Label {
                        text: qsTr("Backups")
                        color: Theme.gameEditor.cardTitleColor
                        font.pixelSize: Theme.gameEditor.cardTitleFontSize
                        font.weight: Theme.font.strongWeight
                    }
                    PlainLabel {
                        Layout.fillWidth: true
                        text: root.subtitle
                        color: Theme.gameEditor.hintColor
                        font.pixelSize: Theme.gameEditor.hintFontSize
                        elide: Text.ElideRight
                    }
                }
                SettingsButton {
                    text: GameSaves.working ? qsTr("Backing up…") : qsTr("Back up now")
                    primary: true
                    enabled: root.paths.length > 0 && !GameSaves.working
                    onClicked: GameSaves.backUpNow(root.game.id)
                }
                SettingsButton {
                    id: moreButton
                    implicitHeight: Theme.controls.buttonHeight
                    leftPadding: Theme.layout.spacing
                    rightPadding: Theme.layout.spacing
                    iconPath: Icons.more
                    tip: qsTr("More")
                    tipSuppressed: moreMenu.visible
                    onClicked: moreMenu.opened ? moreMenu.close() : moreMenu.open()

                    SettingsMenu {
                        id: moreMenu
                        x: moreButton.width - width
                        y: moreButton.height
                        pops: true
                        popDirection: "below"
                        // The button toggles it; a press on it must not close and reopen it.
                        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

                        SettingsMenuItem {
                            text: qsTr("Open backups folder")
                            enabled: (root.saves.folder ?? "") !== ""
                            onTriggered: {
                                const error = GameRunner.openPath(root.saves.folder)
                                if (error !== "")
                                    root.failed(qsTr("Couldn't open the folder"), error)
                            }
                        }
                        SettingsMenuSeparator {}
                        SettingsMenuItem {
                            danger: true
                            enabled: root.olderCount > 0
                            text: qsTr("Delete %n older backup(s)", "", root.olderCount)
                            keys: qsTr("Keeps the latest and named")
                            onTriggered: root.removeMany(true)
                        }
                        SettingsMenuItem {
                            danger: true
                            enabled: root.backups.length > 0
                            text: qsTr("Delete all %n backup(s)", "", root.backups.length)
                            keys: qsTr("Named ones too")
                            onTriggered: root.removeMany(false)
                        }
                    }
                }
            }

            DialogCallout {
                kind: "note"
                visible: !root.empty && root.emulator !== "" && root.ownFolders === 0
                Layout.leftMargin: Theme.gameEditor.cardPadding
                Layout.rightMargin: Theme.gameEditor.cardPadding
                Layout.bottomMargin: Theme.gameEditor.rowSpacing
                text: qsTr("Covers all of %1's saves, shared by every game it runs.").arg(root.emulator)
            }
            DialogCallout {
                kind: "warning"
                visible: root.fallback
                Layout.leftMargin: Theme.gameEditor.cardPadding
                Layout.rightMargin: Theme.gameEditor.cardPadding
                Layout.bottomMargin: leftOut.visible ? Theme.layout.spacingSmall : Theme.gameEditor.rowSpacing
                text: qsTr("No save folders are known, so the whole Proton prefix is backed up, without Proton's own files.")
            }
            PlainLabel {
                id: leftOut
                visible: root.fallback && text !== ""
                Layout.fillWidth: true
                Layout.leftMargin: Theme.gameEditor.cardPadding
                Layout.rightMargin: Theme.gameEditor.cardPadding
                Layout.bottomMargin: Theme.gameEditor.rowSpacing
                wrapMode: Text.WordWrap
                color: Theme.gameEditor.hintColor
                font.pixelSize: Theme.gameEditor.hintFontSize
                text: root.saves.leftOut ?? ""
            }

            SavesBackupList {
                cornerRadius: root.changesPending ? 0 : Math.max(0, Theme.gameEditor.cardRadius - Theme.gameEditor.cardBorderWidth)
                color: "transparent"
                border.width: 0
                radius: 0
                backups: root.backups
                gameId: root.game.id ?? ""
                cloudSync: root.saves.cloudSync ?? false
                faintActions: true
                faintOpacity: Theme.controls.skippedOpacity
                limit: 3
                onFailed: (title, error) => root.failed(title, error)
                onUndoOffered: (text, link) => root.undoOffered(text, link)
            }

            DialogCallout {
                kind: "note"
                visible: !root.empty && root.changesPending
                Layout.leftMargin: Theme.gameEditor.cardPadding
                Layout.rightMargin: Theme.gameEditor.cardPadding
                Layout.topMargin: Theme.gameEditor.rowSpacing
                Layout.bottomMargin: Theme.gameEditor.rowSpacing
                text: qsTr("Backing up, renaming, deleting and restoring happen at once. Cancel doesn't undo them.")
            }
        }
    }
}
