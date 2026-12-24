pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
SettingsPage {
    id: root

    readonly property string description: qsTr("Your library's data, backups and tags.")

    readonly property string query: search.text.trim().toLowerCase()
    readonly property bool searching: query !== ""
    function matches(...texts) {
        return !searching || texts.some(t => t.toLowerCase().includes(query))
    }
    readonly property var tags: Library.tags.filter(t => matches(t.name))
    readonly property var hiddenGames: Library.hiddenGames.filter(g => matches(g.title, g.platformName))
    readonly property var removedGames: Library.removedGames.filter(g => matches(g.title, g.platformName))
    readonly property var missingTags: Library.missingDefaultTags
    readonly property var libraryProblems: Problems.entries.filter(p => p.sources.includes("library")).map(p => p.message)
    readonly property var problems: libraryProblems.filter(p => matches(p))

    // Which side of Hidden and removed games shows until one is picked: Removed only when nothing is hidden.
    property string sidePicked: ""
    property bool gamesOpen: false
    readonly property int gamesLimit: 5
    readonly property string side: {
        const wanted = sidePicked !== "" ? sidePicked
                     : Library.hiddenGames.length === 0 && Library.removedGames.length > 0 ? "removed" : "hidden"
        if (searching && (wanted === "hidden" ? hiddenGames : removedGames).length === 0)
            return wanted === "hidden" && removedGames.length > 0 ? "removed"
                 : wanted === "removed" && hiddenGames.length > 0 ? "hidden" : wanted
        return wanted
    }
    readonly property var sideGames: side === "hidden" ? hiddenGames : removedGames
    readonly property var shownGames: gamesOpen ? sideGames : sideGames.slice(0, gamesLimit)
    readonly property bool gamesShown: !searching || hiddenGames.length + removedGames.length > 0
    readonly property bool newGamesShown: matches(qsTr("New games"), qsTr("New badge duration"),
                                                  qsTr("New badge"), qsTr("Recently added"), qsTr("Days"))
    readonly property bool tagsShown: !searching || tags.length > 0
    readonly property bool colorsShown: matches(qsTr("Tag colors"), qsTr("Edit in Colors"), qsTr("Palette"))

    signal showColors(string section)
    signal suggestTagsFromIgdb()
    signal message(string text, var link)
    signal failed(string title, string error, var link)

    property bool paletteCustomized: Theme.isCustomized("tags", "palette")

    Connections {
        target: Theme
        function onValueChanged() { root.paletteCustomized = Theme.isCustomized("tags", "palette") }
        function onActiveThemeChanged() { root.paletteCustomized = Theme.isCustomized("tags", "palette") }
    }
    function focusSearch() {
        search.forceActiveFocus()
        search.selectAll()
    }
    function clearSearch() {
        if (search.text === "")
            return false
        search.clear()
        return true
    }
    readonly property bool dataShown: matches(qsTr("Data folder"), qsTr("Move data folder"), qsTr("Move again"), qsTr("Move back"),
                                              qsTr("Removes the link"))
    // DataMove is made on first use: not before this page is shown.
    readonly property string dataPath: visible ? DataMove.path : ""
    readonly property string dataMovedTo: visible ? DataMove.movedTo : ""
    readonly property string dataLocked: visible ? DataMove.lockedText : ""
    readonly property real dataBytes: visible ? DataMove.bytes : -1
    onVisibleChanged: {
        if (visible && dataShown)
            DataMove.measure()
        if (visible && syncShown)
            DeviceSyncSettings.refresh()
    }
    readonly property bool syncShown: matches(qsTr("Sync with other devices"), qsTr("Sync play history"),
                                              qsTr("Folder"), qsTr("This device's name"),
                                              qsTr("Other devices"), qsTr("Play history"), qsTr("Syncthing"))
    // DeviceSyncSettings is made on first use: not before this page is shown.
    readonly property bool syncEnabled: visible && DeviceSyncSettings.enabled
    readonly property string syncFolder: visible ? DeviceSyncSettings.folder : ""
    readonly property string syncName: visible ? DeviceSyncSettings.deviceName : ""
    readonly property var syncDevices: visible ? DeviceSyncSettings.devices : []
    readonly property var syncDuplicates: visible ? DeviceSyncSettings.duplicates : []
    readonly property bool backupShown: matches(qsTr("Backup"), qsTr("Back up library"), qsTr("Back up saves"),
                                                qsTr("Import"), qsTr("Moved aside"), qsTr("Scheduled backups"),
                                                qsTr("Every day"), qsTr("Every week"),
                                                qsTr("Every month"), qsTr("Custom…"), qsTr("Folder"))
    // Backups is made on first use: not before this page is shown.
    readonly property var lastBackups: visible ? Backups.last : ({})
    readonly property var schedule: visible ? Backups.schedule : ({})
    function statusOf(kind) {
        const problem = schedule.problem?.[kind] ?? ""
        if (problem !== "")
            return problem
        const last = lastBackups[kind]?.text ?? qsTr("Not backed up yet")
        const next = schedule.next?.[kind] ?? ""
        return next !== "" ? qsTr("%1 · %2").arg(last).arg(next) : last
    }
    readonly property var movedAside: visible ? Backups.movedAside : []

    readonly property bool gameSavesShown: matches(qsTr("Game saves"), qsTr("Save locations list"), qsTr("Ludusavi"),
                                                   qsTr("Update now"), qsTr("Backup folder"),
                                                   qsTr("Backups kept per game"))
    // SavesSettings is made on first use: not before this page is shown.
    readonly property string savesStatus: visible ? SavesSettings.status : ""
    readonly property bool savesUpdating: visible && SavesSettings.updating
    readonly property string savesFolder: visible ? SavesSettings.folder : ""
    readonly property int savesKeep: visible ? SavesSettings.keep : 5

    extras: [
        LazyFolderDialog {
            id: syncFolderDialog
            title: qsTr("Choose the folder to share play history through")
            onPicked: path => root.errorText = DeviceSyncSettings.setFolder(path)
        },
        LazyFolderDialog {
            id: savesFolderDialog
            title: qsTr("Choose the folder for game save backups")
            onPicked: path => root.errorText = SavesSettings.setFolder(path)
        },
        LazyFolderDialog {
            id: scheduleFolderDialog
            title: qsTr("Choose the folder for scheduled backups")
            onPicked: path => scheduleFolder.error = Backups.setScheduleFolder(path)
        },
        Loader {
            id: backupDialog
            active: false
            sourceComponent: BackupDialog {}
        },
        Loader {
            id: importDialog
            active: false
            sourceComponent: ImportDialog { hostWindow: importDialog.Window.window }
        },
        Loader {
            id: dataMoveDialog
            active: false
            sourceComponent: DataMoveDialog {}
        }
    ]

    function moveData(folder, startNow) {
        dataMoveDialog.active = true
        dataMoveDialog.item.ask(folder, startNow)
    }

    function moveDataBack(startNow) {
        dataMoveDialog.active = true
        dataMoveDialog.item.askBack(startNow)
    }

    function backUp(kind) {
        backupDialog.active = true
        backupDialog.item.ask(kind)
    }

    function importBackup() {
        importDialog.active = true
        importDialog.item.pick()
    }

    function reveal(item) {
        // For screenshots: search:<text> types into the page's search, newtag:<text> into the new tag's field,
        // rename:<tag> starts renaming a tag.
        if (item.startsWith("search:")) {
            search.text = item.slice("search:".length)
            return
        }
        if (item.startsWith("newtag:")) {
            newTagField.text = item.slice("newtag:".length)
            item = "tags"
        } else if (item.startsWith("rename:")) {
            renaming = item.slice("rename:".length)
            item = "tags"
        }
        if (item === "backup-library" || item === "backup-saves") {
            backUp(item.slice("backup-".length))
            item = "backup"
        } else if (item === "import") {
            importBackup()
            item = "backup"
        }
        if (item === "saves_update") {
            SavesSettings.update()
            item = "saves"
        }
        if (item === "data_move") {
            // For screenshots: LATTIS_DATA_MOVE_TO names the folder to check, _START moves into it.
            const hook = DataMove.screenshotMove()
            moveData(hook.folder ?? "", hook.start ?? false)
            item = "data"
        }
        if (item === "data_move_back") {
            moveDataBack(DataMove.screenshotMove().start ?? false)
            item = "data"
        }
        if (item === "hidden" || item === "removed") {
            sidePicked = item
            gamesOpen = false
        }
        const header = { data: dataHeader, tags: tagsHeader, tags_colors: colorsCard, new_games: newGamesHeader, hidden: gamesHeader, removed: gamesHeader, backup: backupHeader, scheduled: backupHeader, saves: gameSavesHeader, problems: problemsHeader }[item]
        if (header !== undefined) {
            revealHeader = header
            revealDone.restart()
            Qt.callLater(scrollToReveal)
        }
    }

    // The cards below (Problems arrives after the page opens) are not laid out yet, so the page keeps
    // scrolling to the heading as it grows, for a moment.
    property Item revealHeader: null
    function scrollToReveal() {
        if (revealHeader)
            flickable.contentY = Math.max(0, Math.min(revealHeader.y, flickable.contentHeight - flickable.height))
    }
    Connections {
        target: root.flickable
        function onContentHeightChanged() { root.scrollToReveal() }
    }
    Timer {
        id: revealDone
        interval: 1500
        onTriggered: root.revealHeader = null
    }

    property int pickedColor: -1
    readonly property int newTagColor: pickedColor >= 0 ? pickedColor
        : (Library.tags, Library.nextTagColor(Theme.tags.palette.length))

    function addTag() {
        const name = newTagField.text.trim()
        if (name === "")
            return
        root.errorText = Library.addTag(name, newTagColor)
        if (root.errorText === "") {
            newTagField.text = ""
            pickedColor = -1
        }
    }

    component Swatch: Rectangle {
        id: swatchItem
        property int colorIndex: 0
        property string tip
        signal clicked()

        implicitWidth: Theme.colorPicker.swatchSize
        implicitHeight: Theme.colorPicker.swatchSize
        radius: Theme.controls.inputRadius
        color: Theme.tags.palette.length > 0 ? Theme.tags.palette[colorIndex % Theme.tags.palette.length]
                                              : Theme.palette.surfaceRaised
        border.color: Theme.controls.inputBorder
        border.width: Theme.controls.inputBorderWidth

        MouseArea {
            id: swatchMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: swatchItem.clicked()
        }
        ToolTip.visible: swatchMouse.containsMouse
        ToolTip.delay: Theme.tooltip.delay
        ToolTip.text: tip
    }

    property string renaming: ""

    function finishRename(from, to) {
        renaming = ""
        if (to.trim() !== "" && to.trim() !== from)
            root.errorText = Library.renameTag(from, to.trim())
    }

    AppDialog {
        id: deleteDialog

        carded: false
        title: qsTr("Delete the tag %1?").arg(deleteDialog.tag.name)

        property var tag: ({ name: "", games: 0 })

        SettingsNote {
            Layout.fillWidth: true
            text: deleteDialog.tag.games > 0
                  ? (deleteDialog.tag.games === 1 ? qsTr("1 game loses it. The game itself stays.")
                     : qsTr("%1 games lose it. The games themselves stay.").arg(deleteDialog.tag.games))
                  : qsTr("No game has it.")
        }

        footer: [
            SettingsButton { text: qsTr("Cancel"); onClicked: deleteDialog.close() },
            SettingsButton {
                danger: true
                text: qsTr("Delete")
                onClicked: {
                    root.errorText = Window.window.change(() => Library.removeTag(deleteDialog.tag.name))
                    deleteDialog.close()
                }
            }
        ]
    }

    AppDialog {
        id: trashDialog

        carded: false
        title: qsTr("Move %1 to the trash?").arg(trashDialog.entry.places)

        property var entry: ({ index: -1, places: "" })

        SettingsNote {
            Layout.fillWidth: true
            text: qsTr("What you had before the import. What was restored stays.")
        }

        footer: [
            SettingsButton { text: qsTr("Cancel"); onClicked: trashDialog.close() },
            SettingsButton {
                danger: true
                text: qsTr("Move to trash")
                onClicked: {
                    root.errorText = Backups.deleteMovedAside(trashDialog.entry.index)
                    trashDialog.close()
                }
            }
        ]
    }

    TagPalettePopup {
        id: paletteMenu
        property string tag
        onPicked: index => {
            if (tag === "")
                root.pickedColor = index
            else
                root.errorText = Library.setTagColor(tag, index)
        }
    }

    toolbar: [
        SettingsSearchField {
            id: search
            Layout.fillWidth: true
            placeholderText: qsTr("Search tags, games and problems")
        },
        ProblemsButton {
            sources: ["library"]
            onMessage: (text, link) => root.message(text, link)
            onFailed: (title, error, link) => root.failed(title, error, link)
        }
    ]

    SettingsNote {
        visible: root.searching && root.tags.length + root.hiddenGames.length + root.removedGames.length + root.problems.length === 0 && !root.backupShown && !root.dataShown && !root.syncShown && !root.gameSavesShown && !root.colorsShown
        Layout.fillWidth: true
        text: qsTr("Nothing matches \"%1\".").arg(search.text.trim())
    }

    SettingsSectionHeader {
        id: dataHeader
        visible: root.dataShown
        text: qsTr("Data folder")
        trailingText: root.dataBytes >= 0 ? DataMove.sizeText(root.dataBytes) : ""
    }
    SettingsCard {
        visible: root.dataShown

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            PathField {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                path: root.dataMovedTo !== "" ? root.dataMovedTo : root.dataPath
                keepTail: true
                onCopied: root.message(qsTr("Copied"), null)
            }
            SettingsButton {
                Layout.alignment: Qt.AlignTop
                text: root.dataMovedTo !== "" ? qsTr("Move again…") : qsTr("Move data folder…")
                iconPath: Icons.folder
                unavailable: root.dataLocked !== ""
                tip: root.dataLocked
                onClicked: if (root.dataLocked === "") root.moveData("", false)
            }
        }
        SettingsDivider {
            visible: root.dataMovedTo !== ""
            outset: true
        }
        SettingsLabeledRow {
            visible: root.dataMovedTo !== ""
            label: qsTr("Move back to %1").arg(DataMove.shown(root.dataPath))
            note: qsTr("Removes the link.")

            SettingsButton {
                text: qsTr("Move back…")
                unavailable: root.dataLocked !== ""
                tip: root.dataLocked
                onClicked: if (root.dataLocked === "") root.moveDataBack(false)
            }
        }
        SettingsStrip {
            visible: root.dataLocked !== ""
            warning: true
            iconPath: Icons.lock
            // The reasons are the app's own words; only the variable's name is set in monospace.
            textFormat: Text.RichText
            text: root.dataLocked.replace("LATTIS_DATA", "<span style=\"font-family:" + Theme.font.monoFamily
                                                         + "\">LATTIS_DATA</span>")
        }
    }

    SettingsSectionHeader { id: syncHeader; visible: root.syncShown; text: qsTr("Sync with other devices") }
    SettingsNote {
        visible: root.syncShown
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Shows which of your computers played a Steam game, and when. Steam's play time stays Steam's.")
    }
    SettingsCard {
        visible: root.syncShown

        SettingsLabeledRow {
            label: qsTr("Sync play history")
            note: !root.syncEnabled ? qsTr("Off")
                  : root.syncFolder === "" ? qsTr("Choose a folder to start.")
                  : qsTr("On")
            noteColor: root.syncEnabled && root.syncFolder === "" ? Theme.controls.problemsText
                                                                  : Theme.controls.descriptionColor

            SettingsSwitch {
                checked: root.syncEnabled
                onToggled: {
                    root.errorText = DeviceSyncSettings.setEnabled(checked)
                    if (checked && root.syncFolder === "")
                        syncFolderDialog.active = true
                }
            }
        }
        SettingsDivider { outset: true; visible: root.syncEnabled }
        ColumnLayout {
            visible: root.syncEnabled
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            SettingsLabeledRow {
                label: qsTr("Folder")
                note: qsTr("Use a folder that Syncthing or a similar tool keeps in sync on your computers. Only play history goes there.")
            }
            PathField {
                Layout.fillWidth: true
                path: root.syncFolder
                missingText: qsTr("No folder chosen")
                editable: true
                pickable: true
                mayBeMissing: true
                keepTail: true
                onCopied: root.message(qsTr("Copied"), null)
                onCommitted: p => root.errorText = DeviceSyncSettings.setFolder(p)
                onPickRequested: syncFolderDialog.active = true
            }
        }
        SettingsDivider { outset: true; visible: root.syncEnabled }
        SettingsLabeledRow {
            visible: root.syncEnabled
            label: qsTr("This device's name")
            note: qsTr("How its sessions are labelled on your other computers.")

            SettingsTextField {
                Layout.preferredWidth: 4 * Theme.settingsWindow.toolbarHeight
                implicitHeight: Theme.controls.inputHeight
                placeholderText: DeviceSyncSettings.defaultName
                text: root.syncName
                onEditingFinished: {
                    if (text.trim() !== root.syncName)
                        root.errorText = DeviceSyncSettings.setDeviceName(text)
                    text = Qt.binding(() => root.syncName)
                }
            }
        }
        SettingsDivider { outset: true; visible: root.syncEnabled }
        SettingsLabeledRow {
            visible: root.syncEnabled
            label: qsTr("Other devices")
            note: root.syncDevices.length === 0 ? qsTr("Nothing from other devices yet.") : ""
        }
        Repeater {
            model: root.syncDevices

            RowLayout {
                id: deviceRow
                required property var modelData
                Layout.fillWidth: true
                spacing: Theme.layout.spacing

                PlainLabel {
                    Layout.fillWidth: true
                    text: deviceRow.modelData.name
                    color: Theme.controls.labelColor
                    font.pixelSize: Theme.controls.labelFontSize
                    elide: Text.ElideRight
                }
                PlainLabel {
                    visible: deviceRow.modelData.updated !== ""
                    text: qsTr("Last updated %1").arg(deviceRow.modelData.updated)
                    color: Theme.controls.descriptionColor
                    font.pixelSize: Theme.controls.descriptionFontSize
                }
            }
        }
        SettingsStrip {
            visible: root.syncEnabled && root.syncDuplicates.length > 0
            warning: true
            text: qsTr("More than one device is named %1. Rename one so their sessions can be told apart.")
                      .arg(root.syncDuplicates.join(", "))
        }
    }

    SettingsSectionHeader { id: backupHeader; visible: root.backupShown; text: qsTr("Backup") }
    SettingsCard {
        visible: root.backupShown
        Repeater {
            model: [
                { kind: "library", name: qsTr("Library"), button: qsTr("Back up"),
                  what: qsTr("Games, art, themes, settings and API keys. Never ROMs.") },
                { kind: "saves", name: qsTr("Saves"), button: qsTr("Back up"),
                  what: qsTr("Emulator saves, keys and firmware, plus Linux, Steam and Proton games.") },
            ]

            ColumnLayout {
                id: backupRow
                required property var modelData
                Layout.fillWidth: true
                spacing: Theme.layout.spacing

                SettingsLabeledRow {
                    label: backupRow.modelData.name
                    help: backupRow.modelData.what
                    note: root.statusOf(backupRow.modelData.kind)
                    noteColor: (root.schedule.problem?.[backupRow.modelData.kind] ?? "") !== ""
                               ? Theme.gameEditor.errorColor : Theme.controls.descriptionColor

                    ScheduleControl {
                        kind: backupRow.modelData.kind
                        days: root.schedule[backupRow.modelData.kind] ?? 0
                        onFailed: error => root.errorText = error
                    }
                    SettingsButton {
                        text: backupRow.modelData.button
                        iconPath: Icons.download
                        onClicked: root.backUp(backupRow.modelData.kind)
                    }
                }
                SettingsDivider { outset: true }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing
            // Kept in place while both schedules are off, so turning one on moves nothing.
            enabled: root.schedule.any ?? false
            opacity: enabled ? 1 : Theme.controls.skippedOpacity

            SettingsLabeledRow {
                label: qsTr("Folder")
                note: qsTr("Older scheduled backups go to the trash. Other files in it are never touched.")

                PlainLabel {
                    text: qsTr("Keep")
                    color: Theme.controls.labelColor
                    font.pixelSize: Theme.controls.labelFontSize
                }
                SettingsTextField {
                    Layout.preferredWidth: Theme.settingsWindow.toolbarHeight + 12
                    implicitHeight: Theme.controls.inputHeight
                    horizontalAlignment: TextInput.AlignHCenter
                    validator: IntValidator { bottom: 1; top: 1000 }
                    text: root.schedule.keep ?? 5
                    onEditingFinished: {
                        if (parseInt(text) !== root.schedule.keep)
                            root.errorText = Backups.setScheduleKeep(parseInt(text))
                        text = Qt.binding(() => root.schedule.keep ?? 5)
                    }
                }
            }
            PathField {
                id: scheduleFolder
                Layout.fillWidth: true
                path: root.schedule.folder ?? ""
                editable: true
                pickable: true
                mayBeMissing: true
                keepTail: true
                onCopied: root.message(qsTr("Copied"), null)
                onCommitted: p => error = Backups.setScheduleFolder(p)
                onPickRequested: scheduleFolderDialog.active = true

                SettingsButton {
                    visible: root.schedule.folder !== root.schedule.defaultFolder
                    flat: true
                    text: qsTr("Reset")
                    onClicked: scheduleFolder.error = Backups.setScheduleFolder("")
                }
            }
        }
        SettingsDivider { outset: true }
        SettingsLabeledRow {
            label: qsTr("Import")
            note: qsTr("Restores a backup. What it replaces is moved aside.")

            SettingsButton {
                text: qsTr("Import…")
                iconPath: Icons.upload
                onClicked: root.importBackup()
            }
        }

        Repeater {
            model: root.movedAside

            Rectangle {
                id: asideRow
                required property var modelData
                required property int index
                readonly property real bleed: Theme.settingsWindow.cardPadding + Theme.settingsWindow.rowPadding
                property bool open: false
                // Reaches the card's edges, as the dividers do. The card's spacing above the first
                // row stays, as it does above every divider, so the row before isn't cut; between
                // two of these it is taken back, and the last one also takes back the padding below.
                Layout.fillWidth: true
                Layout.leftMargin: -bleed
                Layout.rightMargin: -bleed
                Layout.topMargin: index > 0 ? -Theme.layout.spacing : 0
                Layout.bottomMargin: index === root.movedAside.length - 1 ? -bleed : 0
                implicitHeight: asideColumn.implicitHeight
                bottomLeftRadius: index === root.movedAside.length - 1 ? Theme.settingsWindow.cardRadius : 0
                bottomRightRadius: bottomLeftRadius
                // A row like the others, only tinted: it is something left to clean up.
                color: Qt.alpha(Theme.notice.warningTint, Theme.notice.tintOpacity / 2)

                ColumnLayout {
                    id: asideColumn
                    anchors.left: parent.left
                    anchors.right: parent.right
                    spacing: 0

                    SettingsDivider {}

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: asideRow.bleed
                        Layout.rightMargin: asideRow.bleed
                        Layout.topMargin: Theme.settingsWindow.rowPadding
                        Layout.bottomMargin: Theme.settingsWindow.rowPadding
                        spacing: Theme.layout.spacing

                        AbstractButton {
                            id: chevron
                            Layout.alignment: Qt.AlignVCenter
                            implicitWidth: Theme.controls.iconSize
                            implicitHeight: Theme.controls.iconSize
                            hoverEnabled: true
                            ToolTip.visible: hovered
                            ToolTip.delay: Theme.tooltip.delay
                            ToolTip.text: asideRow.open ? qsTr("Hide the folders") : qsTr("Show the folders")
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                            background: null
                            contentItem: Icon {
                                path: Icons.chevronRight
                                size: Theme.controls.iconSize
                                color: Theme.notice.warningIcon
                                rotation: asideRow.open ? 90 : 0
                                Behavior on rotation { enabled: Motion.on; MotionNumber {} }
                            }
                            onClicked: asideRow.open = !asideRow.open
                        }
                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            PlainLabel {
                                Layout.fillWidth: true
                                text: asideRow.modelData.title
                                color: Theme.controls.labelColor
                                font.pixelSize: Theme.controls.labelFontSize
                                elide: Text.ElideMiddle
                            }
                            SettingsNote {
                                Layout.fillWidth: true
                                text: asideRow.modelData.text
                            }
                        }
                        SettingsButton {
                            text: qsTr("Show")
                            flat: true
                            onClicked: GameRunner.openUrl(asideRow.modelData.folder)
                        }
                        SettingsButton {
                            text: qsTr("Delete")
                            flat: true
                            // Flat takes the fill away, so the danger color goes to the text.
                            textColor: Theme.menu.dangerText
                            onClicked: {
                                trashDialog.entry = asideRow.modelData
                                trashDialog.open()
                            }
                        }
                    }
                    ColumnLayout {
                        visible: asideRow.open
                        Layout.fillWidth: true
                        Layout.leftMargin: asideRow.bleed + Theme.controls.iconSize + Theme.layout.spacing
                        Layout.rightMargin: asideRow.bleed
                        Layout.bottomMargin: Theme.settingsWindow.rowPadding
                        spacing: 2

                        Repeater {
                            model: asideRow.modelData.paths
                            SettingsNote {
                                required property string modelData
                                Layout.fillWidth: true
                                text: modelData
                                wrapMode: Text.NoWrap
                                elide: Text.ElideMiddle
                            }
                        }
                        SettingsNote {
                            visible: asideRow.modelData.more > 0
                            text: qsTr("and %1 more").arg(asideRow.modelData.more)
                        }
                    }
                }
            }
        }
    }

    SettingsSectionHeader { id: gameSavesHeader; visible: root.gameSavesShown; text: qsTr("Game saves") }
    SettingsNote {
        visible: root.gameSavesShown
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("Where automatic save backups go, and how many are kept.")
    }
    SettingsCard {
        visible: root.gameSavesShown

        SettingsLabeledRow {
            label: qsTr("Save locations list")
            note: qsTr("From Ludusavi. Checked daily while automatic backup is on.")
            status: root.savesStatus

            SettingsButton {
                text: qsTr("Update now")
                iconPath: Icons.download
                enabled: !root.savesUpdating
                onClicked: SavesSettings.update()
            }
        }
        SettingsDivider { outset: true }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            SettingsLabeledRow {
                label: qsTr("Backup folder")
                note: qsTr("One folder per game. A synced folder shares them between computers.")
            }
            PathField {
                Layout.fillWidth: true
                path: root.savesFolder
                editable: true
                pickable: true
                mayBeMissing: true
                keepTail: true
                onCopied: root.message(qsTr("Copied"), null)
                onCommitted: p => root.errorText = SavesSettings.setFolder(p)
                onPickRequested: savesFolderDialog.active = true

                SettingsButton {
                    visible: root.savesFolder !== SavesSettings.defaultFolder
                    flat: true
                    text: qsTr("Reset")
                    onClicked: root.errorText = SavesSettings.setFolder("")
                }
            }
        }
        SettingsDivider { outset: true }
        SettingsLabeledRow {
            label: qsTr("Backups kept per game")
            note: qsTr("Older ones go to the trash.")

            SettingsTextField {
                Layout.preferredWidth: Theme.settingsWindow.toolbarHeight + 12
                implicitHeight: Theme.controls.inputHeight
                horizontalAlignment: TextInput.AlignHCenter
                validator: IntValidator { bottom: 1; top: 100 }
                text: root.savesKeep
                onEditingFinished: {
                    if (parseInt(text) !== root.savesKeep) {
                        root.errorText = SavesSettings.setKeep(parseInt(text))
                        text = Qt.binding(() => root.savesKeep)
                    }
                }
            }
        }
    }

    SettingsSectionHeader { id: newGamesHeader; visible: root.newGamesShown; text: qsTr("New games") }
    SettingsCard {
        visible: root.newGamesShown

        SettingsLabeledRow {
            label: qsTr("New badge duration")
            note: qsTr("How many days a newly added game keeps its New badge in Recently added, or until you play it. 0 turns it off.")

            SettingsTextField {
                Layout.preferredWidth: Theme.settingsWindow.toolbarHeight + 12
                implicitHeight: Theme.controls.inputHeight
                horizontalAlignment: TextInput.AlignHCenter
                validator: IntValidator { bottom: 0; top: 365 }
                text: General.newDays
                onEditingFinished: {
                    if (text !== "" && parseInt(text) !== General.newDays)
                        root.errorText = General.setNewDays(parseInt(text))
                    text = Qt.binding(() => General.newDays)
                }
            }
        }
    }

    SettingsSectionHeader {
        id: gamesHeader
        visible: root.gamesShown
        text: qsTr("Hidden and removed games")
    }
    SettingsCard {
        visible: root.gamesShown

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            SegmentedToggle {
                accessibleName: qsTr("Hidden or removed games")
                choices: [{ id: "hidden", text: qsTr("Hidden %1").arg(root.hiddenGames.length) },
                          { id: "removed", text: qsTr("Removed %1").arg(root.removedGames.length) }]
                current: root.side
                onPicked: id => {
                    root.sidePicked = id
                    root.gamesOpen = false
                }
            }
            SettingsNote {
                visible: root.side === "removed"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignRight
                elide: Text.ElideRight
                wrapMode: Text.NoWrap
                text: qsTr("Skipped by scans and syncs until you put them back.")
            }
            Item {
                visible: root.side !== "removed"
                Layout.fillWidth: true
            }
        }

        SettingsNote {
            visible: root.sideGames.length === 0
            Layout.fillWidth: true
            Layout.topMargin: Theme.layout.spacing * 2
            Layout.bottomMargin: Theme.layout.spacing
            horizontalAlignment: Text.AlignHCenter
            text: (root.side === "hidden" ? Library.hiddenGames : Library.removedGames).length > 0
                  ? qsTr("None match the search.")
                  : root.side === "hidden" ? qsTr("No hidden games. Hide one from its right-click menu.")
                                           : qsTr("No removed games. \"Remove from Lattis\" in a game's menu takes it out for good.")
        }

        Repeater {
            model: root.shownGames

            ColumnLayout {
                id: gameRow
                required property var modelData
                required property int index
                Layout.fillWidth: true
                spacing: Theme.layout.spacing

                SettingsDivider {
                    outset: true
                    Layout.topMargin: Theme.layout.spacing
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.layout.spacing

                    PlainLabel {
                        Layout.fillWidth: true
                        text: gameRow.modelData.title
                        color: Theme.controls.labelColor
                        font.pixelSize: Theme.controls.labelFontSize
                        elide: gameRow.modelData.kind === "rom" ? Text.ElideMiddle : Text.ElideRight
                    }
                    SettingsNote { text: gameRow.modelData.platformName }
                    SettingsButton {
                        text: root.side === "hidden" ? qsTr("Unhide") : qsTr("Put back")
                        tip: qsTr("The next scan or sync finds it again.")
                        onClicked: root.errorText = root.side === "hidden"
                            ? Library.unhideGame(gameRow.modelData.id)
                            : Library.restoreRemovedGame(gameRow.modelData.platform, gameRow.modelData.key)
                    }
                }
            }
        }

        FoldFooter {
            visible: root.sideGames.length > root.gamesLimit
            Layout.fillWidth: true
            Layout.topMargin: Theme.layout.spacing
            Layout.leftMargin: -(Theme.settingsWindow.cardPadding + Theme.settingsWindow.rowPadding)
            Layout.rightMargin: -(Theme.settingsWindow.cardPadding + Theme.settingsWindow.rowPadding)
            Layout.bottomMargin: -(Theme.settingsWindow.cardPadding + Theme.settingsWindow.rowPadding)
            cornerRadius: Theme.settingsWindow.cardRadius
            open: root.gamesOpen
            text: root.gamesOpen ? qsTr("Show fewer")
                                 : qsTr("Show %1 more").arg(root.sideGames.length - root.gamesLimit)
            onClicked: root.gamesOpen = !root.gamesOpen
        }
    }

    SettingsSectionHeader { id: tagsHeader; visible: root.tagsShown; text: qsTr("Tags") }
    RowCard {
        visible: root.tagsShown

        RowLayout {
            visible: !root.searching
            Layout.fillWidth: true
            Layout.margins: Theme.settingsWindow.rowPadding
            spacing: Theme.layout.spacing

            Swatch {
                id: newTagSwatch
                colorIndex: root.newTagColor
                tip: qsTr("The new tag's color")
                onClicked: {
                    paletteMenu.tag = ""
                    paletteMenu.openFor(newTagSwatch, root.newTagColor)
                }
            }
            SettingsTextField {
                id: newTagField
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.controls.inputHeight
                placeholderText: qsTr("New tag")
                onAccepted: root.addTag()
            }
            SettingsButton {
                text: qsTr("Add tag")
                iconPath: Icons.add
                outlined: true
                enabled: newTagField.text.trim() !== ""
                onClicked: root.addTag()
            }
        }
        Label {
            // Tag names are case-sensitive: say so before making a near-twin.
            readonly property string typed: newTagField.text.trim()
            readonly property string twin: typed === "" || Library.tags.some(t => t.name === typed) ? ""
                : Library.tags.find(t => t.name.toLowerCase() === typed.toLowerCase())?.name ?? ""
            visible: !root.searching && twin !== ""
            Layout.fillWidth: true
            Layout.leftMargin: Theme.settingsWindow.rowPadding
            Layout.rightMargin: Theme.settingsWindow.rowPadding
            Layout.bottomMargin: Theme.settingsWindow.rowPadding
            text: qsTr("A tag called %1 exists. Tags are case-sensitive, so this adds another.").arg(twin)
            color: Theme.controls.problemsText
            font.pixelSize: Theme.controls.descriptionFontSize
            wrapMode: Text.WordWrap
        }

        SettingsNote {
            visible: !root.searching && Library.tags.length === 0
            Layout.fillWidth: true
            Layout.margins: Theme.settingsWindow.rowPadding
            horizontalAlignment: Text.AlignHCenter
            text: qsTr("No tags yet. Add one here, or to a game in its settings.")
        }

        SettingsDivider { visible: !root.searching && root.tags.length > 0 }
        GridLayout {
            id: tagGrid
            // The counts share a width, so the buttons line up down the column.
            TextMetrics {
                id: countWidth
                font.pixelSize: Theme.controls.descriptionFontSize
                text: qsTr("%1 games").arg(999)
            }
            visible: root.tags.length > 0
            Layout.fillWidth: true
            flow: GridLayout.TopToBottom
            rows: Math.ceil(root.tags.length / 2)
            columnSpacing: 0
            rowSpacing: 0

            Repeater {
                model: root.tags

                Item {
                    id: tagCell
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.alignment: Qt.AlignTop
                    implicitHeight: tagRow.implicitHeight

                    Rectangle {
                        visible: tagCell.index >= tagGrid.rows && Theme.settingsWindow.rowDividers
                        width: 1
                        height: parent.height
                        color: Theme.settingsWindow.rowDivider
                    }

                ColumnLayout {
                    id: tagRow
                    readonly property var modelData: tagCell.modelData
                    readonly property int index: tagCell.index
                    readonly property bool renamingThis: root.renaming === modelData.name
                    width: parent.width
                    spacing: 0

                    SettingsDivider { visible: tagRow.index % tagGrid.rows !== 0 && Theme.settingsWindow.rowDividers }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.margins: Theme.settingsWindow.rowPadding
                        spacing: Theme.layout.spacing

                        HoverHandler { id: rowHover }

                        Swatch {
                            id: swatch
                            colorIndex: tagRow.modelData.color
                            tip: qsTr("Change the color")
                            onClicked: {
                                paletteMenu.tag = tagRow.modelData.name
                                paletteMenu.openFor(swatch, tagRow.modelData.color)
                            }
                        }

                        PlainLabel {
                            visible: !tagRow.renamingThis
                            Layout.fillWidth: tagRow.modelData.listed
                            // Only an unlisted tag's name is capped, to leave room for its pill;
                            // a cap on every name would leave the rest of a wide row empty.
                            Layout.maximumWidth: tagRow.modelData.listed ? Number.POSITIVE_INFINITY : tagRow.width / 2
                            text: tagRow.modelData.name
                            color: Theme.controls.labelColor
                            font.pixelSize: Theme.controls.labelFontSize
                            elide: Text.ElideRight
                        }
                        StatusPill {
                            visible: !tagRow.modelData.listed && !tagRow.renamingThis
                            text: qsTr("Unlisted")
                            tint: Theme.gameEditor.hintColor

                            HoverHandler { id: pillHover }
                            ToolTip.visible: pillHover.hovered
                            ToolTip.delay: Theme.tooltip.delay
                            ToolTip.text: qsTr("Not in tags.toml")
                        }
                        Item {
                            visible: !tagRow.modelData.listed && !tagRow.renamingThis
                            Layout.fillWidth: true
                        }
                        SettingsTextField {
                            id: nameField
                            visible: tagRow.renamingThis
                            Layout.fillWidth: true
                            onVisibleChanged: if (visible) {
                                text = tagRow.modelData.name
                                forceActiveFocus()
                                selectAll()
                            }
                            onAccepted: root.finishRename(tagRow.modelData.name, text)
                            onActiveFocusChanged: if (!activeFocus && visible) root.renaming = ""
                        }

                        SettingsNote {
                            Layout.preferredWidth: countWidth.width
                            wrapMode: Text.NoWrap
                            horizontalAlignment: Text.AlignRight
                            text: tagRow.modelData.games === 1 ? qsTr("1 game")
                                                               : qsTr("%1 games").arg(tagRow.modelData.games)
                        }
                        // Quiet until the row is under the pointer or a button has the keyboard.
                        RowLayout {
                            spacing: 0
                            opacity: rowHover.hovered || editButton.activeFocus || deleteButton.activeFocus
                                     || editButton.hovered || deleteButton.hovered ? 1 : Theme.controls.quietOpacity
                            Behavior on opacity { enabled: Motion.fades; MotionNumber {} }

                            SettingsButton {
                                id: editButton
                                flat: true
                                leftPadding: (implicitHeight - Theme.controls.iconSize) / 2
                                rightPadding: leftPadding
                                iconPath: Icons.editLine
                                tip: qsTr("Rename %1").arg(tagRow.modelData.name)
                                onClicked: root.renaming = tagRow.modelData.name
                            }
                            SettingsButton {
                                id: deleteButton
                                flat: true
                                leftPadding: (implicitHeight - Theme.controls.iconSize) / 2
                                rightPadding: leftPadding
                                iconPath: Icons.close
                                tip: qsTr("Delete %1").arg(tagRow.modelData.name)
                                onClicked: {
                                    deleteDialog.tag = tagRow.modelData
                                    deleteDialog.open()
                                }
                            }
                        }
                    }
                }
                }
            }

            // An odd number: the right column's empty last place has the line
            // above it too, level with the left column's.
            Item {
                visible: root.tags.length % 2 === 1 && Theme.settingsWindow.rowDividers
                Layout.preferredWidth: 1
                Layout.fillWidth: true
                Layout.fillHeight: true

                Rectangle {
                    visible: root.tags.length > 1
                    width: parent.width
                    height: 1
                    color: Theme.settingsWindow.rowDivider
                }
                Rectangle {
                    width: 1
                    height: parent.height
                    color: Theme.settingsWindow.rowDivider
                }
            }
        }

        SettingsDivider { visible: !root.searching }
        RowLayout {
            visible: !root.searching
            Layout.fillWidth: true
            Layout.margins: Theme.settingsWindow.rowPadding
            spacing: Theme.layout.spacing

            SettingsNote {
                id: footNote
                Layout.fillWidth: true
                visible: text !== ""
                // With no tags every default is missing: the count would say nothing, the missing keys do.
                readonly property bool noKeys: !Metadata.hasIgdbKeys && (Library.tags.length === 0 || root.missingTags.length === 0)
                text: noKeys ? qsTr("Add your IGDB keys in Settings → Metadata to suggest tags.")
                      : root.missingTags.length === 0 ? ""
                      : root.missingTags.length === 1 ? qsTr("1 default tag isn't in your list")
                      : qsTr("%1 default tags aren't in your list").arg(root.missingTags.length)

                HoverHandler { id: footHover; enabled: !footNote.noKeys && root.missingTags.length > 0 }
                ToolTip.visible: footHover.hovered && !footNote.noKeys && root.missingTags.length > 0
                ToolTip.delay: Theme.tooltip.delay
                ToolTip.text: root.missingTags.join(", ")
            }
            Item {
                visible: !footNote.visible
                Layout.fillWidth: true
            }
            SettingsButton {
                text: qsTr("Suggest from IGDB")
                iconPath: Icons.search
                outlined: true
                enabled: Metadata.hasIgdbKeys
                tip: qsTr("Look every game up on IGDB and review the tags that fit it before adding them")
                onClicked: root.suggestTagsFromIgdb()
            }
            SettingsButton {
                visible: root.missingTags.length > 0
                text: qsTr("Add default tags")
                iconPath: Icons.add
                outlined: true
                tip: root.missingTags.length === 1 ? qsTr("Adds 1 tag")
                     : qsTr("Adds %1 tags").arg(root.missingTags.length)
                onClicked: root.errorText = Library.addDefaultTags()
            }
        }
    }

    SettingsCard {
        id: colorsCard
        visible: root.colorsShown
        Layout.topMargin: Theme.layout.spacing

        SettingsLabeledRow {
            label: qsTr("Tag colors")
            note: qsTr("Each set of colors keeps its own. Changing one recolors the tags that use it.")

            SettingsButton {
                visible: root.paletteCustomized
                flat: true
                text: qsTr("Reset")
                tip: qsTr("Remove the palette from %1").arg(Theme.activeFile("tags", "palette"))
                onClicked: {
                    const token = Theme.nextResetToken()
                    Theme.resetValue("tags", "palette")
                    SettingUndo.offered(qsTr("%1 reset to default").arg(qsTr("Tag palette")), SettingUndo.resetLink(token))
                }
            }
            SettingsButton {
                text: qsTr("Edit in Colors")
                outlined: true
                tip: qsTr("The Tags section of Colors, saved to %1: text, outline and the circle behind the ×. Sizes and corners are in Style.")
                         .arg(Theme.activeFile("tags", "palette"))
                onClicked: root.showColors("tags")
            }
        }
        ColorListEditor {
            id: paletteEditor
            Layout.fillWidth: true
            Layout.topMargin: Theme.layout.spacing
            section: "tags"
            key: "palette"
            value: Theme.tags.palette
            showHex: false
            maxColumns: 12
        }
        SettingsNote {
            Layout.fillWidth: true
            Layout.topMargin: Theme.layout.spacing
            text: qsTr("Click to edit, right-click to move.")
        }
    }

    SettingsSectionHeader { id: problemsHeader; visible: root.problems.length > 0; text: qsTr("Problems") }
    RowCard {
        visible: root.problems.length > 0

        Repeater {
            model: root.problems

            ColumnLayout {
                id: problemRow
                required property string modelData
                required property int index
                Layout.fillWidth: true
                spacing: 0

                SettingsDivider { visible: problemRow.index > 0 && Theme.settingsWindow.rowDividers }

                Label {
                    Layout.fillWidth: true
                    Layout.margins: Theme.settingsWindow.rowPadding
                    text: problemRow.modelData
                    color: Theme.controls.problemsText
                    wrapMode: Text.WordWrap
                    textFormat: Text.PlainText
                }
            }
        }
    }
}
