pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
SettingsPage {
    id: root

    readonly property string description: qsTr("Backups, hidden and removed games, tags, and anything wrong in the library's files.")

    readonly property string query: search.text.trim().toLowerCase()
    readonly property bool searching: query !== ""
    function matches(...texts) {
        return !searching || texts.some(t => t.toLowerCase().includes(query))
    }
    readonly property var tags: Library.tags.filter(t => matches(t.name))
    readonly property var hiddenGames: Library.hiddenGames.filter(g => matches(g.title, g.platformName))
    readonly property var removedGames: Library.removedGames.filter(g => matches(g.title, g.platformName))
    readonly property var libraryProblems: Problems.entries.filter(p => p.sources.includes("library")).map(p => p.message)
    readonly property var problems: libraryProblems.filter(p => matches(p))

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
    readonly property bool dataShown: matches(qsTr("Data folder"), qsTr("Move data folder"), qsTr("Move again"), qsTr("Move back to default"))
    // DataMove is made on first use: not before this page is shown.
    readonly property string dataPath: visible ? DataMove.path : ""
    readonly property string dataMovedTo: visible ? DataMove.movedTo : ""
    readonly property string dataLocked: visible ? DataMove.lockedText : ""
    readonly property real dataBytes: visible ? DataMove.bytes : -1
    onVisibleChanged: if (visible && dataShown) DataMove.measure()
    readonly property bool backupShown: matches(qsTr("Backup"), qsTr("Back up library"), qsTr("Back up saves"),
                                                qsTr("Import"), qsTr("Moved aside"))
    // Backups is made on first use: not before this page is shown.
    readonly property var lastBackups: visible ? Backups.last : ({})
    readonly property var movedAside: visible ? Backups.movedAside : []

    readonly property bool gameSavesShown: matches(qsTr("Game saves"), qsTr("Ludusavi manifest"), qsTr("Update now"),
                                                   qsTr("Backup folder"), qsTr("Backups kept per game"))
    // SavesSettings is made on first use: not before this page is shown.
    readonly property string savesStatus: visible ? SavesSettings.status : ""
    readonly property bool savesUpdating: visible && SavesSettings.updating
    readonly property string savesFolder: visible ? SavesSettings.folder : ""
    readonly property int savesKeep: visible ? SavesSettings.keep : 5

    extras: [
        LazyFolderDialog {
            id: savesFolderDialog
            title: qsTr("Choose the folder for game save backups")
            onPicked: path => root.errorText = SavesSettings.setFolder(path)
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
        if (item === "backup-library" || item === "backup-saves") {
            backUp(item.slice("backup-".length))
            item = "backup"
        } else if (item === "import") {
            importBackup()
            item = "backup"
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
        const header = { data: dataHeader, tags: tagsHeader, hidden: hiddenHeader, removed: removedHeader, backup: backupHeader, saves: gameSavesHeader, problems: problemsHeader }[item]
        if (header !== undefined)
            Qt.callLater(() => root.flickable.contentY = Math.max(0, Math.min(header.y,
                                   root.flickable.contentHeight - root.flickable.height)))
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
            placeholderText: qsTr("Search tags, hidden and removed games and problems")
        },
        ProblemsButton {
            sources: ["library"]
            onMessage: (text, link) => root.message(text, link)
            onFailed: (title, error, link) => root.failed(title, error, link)
        }
    ]

    SettingsNote {
        visible: root.searching && root.tags.length + root.hiddenGames.length + root.removedGames.length + root.problems.length === 0 && !root.backupShown && !root.dataShown
        Layout.fillWidth: true
        text: qsTr("Nothing matches \"%1\".").arg(search.text.trim())
    }

    SettingsSectionHeader { id: dataHeader; visible: root.dataShown; text: qsTr("Data folder") }
    SettingsCard {
        visible: root.dataShown

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.layout.spacing

                Label {
                    text: root.dataMovedTo !== "" ? qsTr("Stored in another folder") : qsTr("Location")
                    Layout.alignment: Qt.AlignBaseline
                    color: Theme.controls.labelColor
                    font.pixelSize: Theme.controls.labelFontSize
                }
                Label {
                    visible: root.dataBytes >= 0
                    Layout.alignment: Qt.AlignBaseline
                    text: DataMove.sizeText(root.dataBytes)
                    color: Theme.controls.descriptionColor
                    font.pixelSize: Theme.controls.descriptionFontSize
                }
            }
            RowLayout {
                visible: root.dataMovedTo !== ""
                Layout.fillWidth: true
                Layout.topMargin: 2
                spacing: 0

                SettingsNote { text: qsTr("Linked from "); Layout.fillWidth: false }
                PlainLabel {
                    elide: Text.ElideMiddle
                    text: root.dataPath
                    color: Theme.controls.descriptionColor
                    font.family: Theme.font.monoFamily
                    font.pixelSize: Theme.controls.descriptionFontSize
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: Theme.layout.spacing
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
            RowLayout {
                visible: root.dataLocked !== ""
                Layout.fillWidth: true
                Layout.topMargin: Theme.layout.spacingSmall + 2
                spacing: Theme.layout.spacing

                Icon {
                    Layout.alignment: Qt.AlignTop
                    path: Icons.lock
                    size: Theme.controls.descriptionFontSize + 2
                    color: Theme.controls.descriptionColor
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    // The reasons are the app's own words; only the variable's name is set in monospace.
                    textFormat: Text.RichText
                    color: Theme.gameEditor.leadColor
                    font.pixelSize: Theme.controls.descriptionFontSize
                    text: root.dataLocked.replace("LATTIS_DATA", "<span style=\"font-family:" + Theme.font.monoFamily
                                                                 + "\">LATTIS_DATA</span>")
                }
            }
        }
        SettingsDivider {
            visible: root.dataMovedTo !== ""
            outset: true
        }
        RowLayout {
            visible: root.dataMovedTo !== ""
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 0
                Layout.minimumWidth: 0
                Layout.maximumWidth: Number.POSITIVE_INFINITY
                spacing: 2

                Label {
                    text: qsTr("Bring it back")
                    color: Theme.controls.labelColor
                    font.pixelSize: Theme.controls.labelFontSize
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 0

                    SettingsNote { text: qsTr("Back to "); Layout.fillWidth: false }
                    PlainLabel {
                        elide: Text.ElideMiddle
                        text: root.dataPath
                        color: Theme.controls.descriptionColor
                        font.family: Theme.font.monoFamily
                        font.pixelSize: Theme.controls.descriptionFontSize
                    }
                    SettingsNote { text: qsTr(", without the link."); Layout.fillWidth: false }
                }
            }
            SettingsButton {
                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                text: qsTr("Move back…")
                unavailable: root.dataLocked !== ""
                tip: root.dataLocked
                onClicked: if (root.dataLocked === "") root.moveDataBack(false)
            }
        }
    }

    SettingsSectionHeader { id: backupHeader; visible: root.backupShown; text: qsTr("Backup") }
    RowCard {
        visible: root.backupShown

        Repeater {
            model: [
                { kind: "library", name: qsTr("Library"), button: qsTr("Back up library"),
                  what: qsTr("Games, art, themes, settings and the API keys. Never ROMs.") },
                { kind: "saves", name: qsTr("Saves"), button: qsTr("Back up saves"),
                  what: qsTr("Emulator saves, keys and firmware, saves next to ROMs, and the saves of Linux, Steam and Proton games.") },
            ]

            ColumnLayout {
                id: backupRow
                required property var modelData
                required property int index
                Layout.fillWidth: true
                spacing: 0

                SettingsDivider { visible: backupRow.index > 0 && Theme.settingsWindow.rowDividers }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.margins: Theme.settingsWindow.rowPadding
                    spacing: Theme.layout.spacing

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
                        PlainLabel {
                            text: backupRow.modelData.name
                            color: Theme.controls.labelColor
                            font.pixelSize: Theme.controls.labelFontSize
                        }
                        SettingsNote {
                            Layout.fillWidth: true
                            text: backupRow.modelData.what
                        }
                        SettingsNote {
                            Layout.fillWidth: true
                            text: root.lastBackups[backupRow.modelData.kind]?.text ?? qsTr("Not backed up yet.")
                        }
                    }
                    SettingsButton {
                        text: backupRow.modelData.button
                        iconPath: Icons.download
                        onClicked: root.backUp(backupRow.modelData.kind)
                    }
                }
            }
        }

        SettingsDivider {}
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.settingsWindow.rowPadding
            spacing: Theme.layout.spacing

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Label {
                    text: qsTr("Import")
                    color: Theme.controls.labelColor
                    font.pixelSize: Theme.controls.labelFontSize
                }
                SettingsNote {
                    Layout.fillWidth: true
                    text: qsTr("Restores either backup. What it replaces is moved aside, not deleted.")
                }
            }
            SettingsButton {
                text: qsTr("Import")
                iconPath: Icons.upload
                onClicked: root.importBackup()
            }
        }

        Repeater {
            model: root.movedAside

            ColumnLayout {
                id: asideRow
                required property var modelData
                Layout.fillWidth: true
                spacing: 0

                SettingsDivider {}

                RowLayout {
                    Layout.fillWidth: true
                    Layout.margins: Theme.settingsWindow.rowPadding
                    spacing: Theme.layout.spacing

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0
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
                    SettingsButton {
                        text: qsTr("Show")
                        iconPath: Icons.folder
                        onClicked: GameRunner.openUrl(asideRow.modelData.folder)
                    }
                    SettingsButton {
                        text: qsTr("Delete")
                        danger: true
                        onClicked: {
                            trashDialog.entry = asideRow.modelData
                            trashDialog.open()
                        }
                    }
                }
            }
        }
    }

    SettingsSectionHeader { id: gameSavesHeader; visible: root.gameSavesShown; text: qsTr("Game saves") }
    RowCard {
        visible: root.gameSavesShown

        RowLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.settingsWindow.rowPadding
            spacing: Theme.layout.spacing

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Label {
                    text: qsTr("Ludusavi manifest")
                    color: Theme.controls.labelColor
                    font.pixelSize: Theme.controls.labelFontSize
                }
                SettingsNote {
                    Layout.fillWidth: true
                    text: qsTr("Where games keep their saves, from the Ludusavi project (data from PCGamingWiki). "
                               + "Downloaded the first time automatic backup is turned on, then checked once a day "
                               + "while it is on.")
                }
                SettingsNote {
                    Layout.fillWidth: true
                    text: root.savesStatus
                }
            }
            SettingsButton {
                text: qsTr("Update now")
                iconPath: Icons.download
                enabled: !root.savesUpdating
                onClicked: SavesSettings.update()
            }
        }

        SettingsDivider {}
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.settingsWindow.rowPadding
            spacing: Theme.layout.spacing

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Label {
                    text: qsTr("Backup folder")
                    color: Theme.controls.labelColor
                    font.pixelSize: Theme.controls.labelFontSize
                }
                SettingsNote {
                    Layout.fillWidth: true
                    text: qsTr("Each game gets a folder here. Point it at a synced folder to share saves between computers.")
                }
                SettingsNote {
                    Layout.fillWidth: true
                    text: root.savesFolder
                    wrapMode: Text.NoWrap
                    elide: Text.ElideMiddle
                }
            }
            SettingsButton {
                visible: root.savesFolder !== SavesSettings.defaultFolder
                text: qsTr("Default")
                onClicked: root.errorText = SavesSettings.setFolder("")
            }
            SettingsButton {
                text: qsTr("Change")
                iconPath: Icons.folder
                onClicked: savesFolderDialog.active = true
            }
        }

        SettingsDivider {}
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.settingsWindow.rowPadding
            spacing: Theme.layout.spacing

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Label {
                    text: qsTr("Backups kept per game")
                    color: Theme.controls.labelColor
                    font.pixelSize: Theme.controls.labelFontSize
                }
                SettingsNote {
                    Layout.fillWidth: true
                    text: qsTr("Older ones go to the trash.")
                }
            }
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

    SettingsSectionHeader { id: hiddenHeader; visible: !root.searching || root.hiddenGames.length > 0; text: qsTr("Hidden games") }
    SettingsNote {
        visible: !root.searching && Library.hiddenGames.length === 0
        Layout.fillWidth: true
        text: qsTr("No hidden games. \"Hide game\" in a game's settings hides it.")
    }
    RowCard {
        visible: root.hiddenGames.length > 0

        Repeater {
            model: root.hiddenGames

            ColumnLayout {
                id: hiddenRow
                required property var modelData
                required property int index
                Layout.fillWidth: true
                spacing: 0

                SettingsDivider { visible: hiddenRow.index > 0 && Theme.settingsWindow.rowDividers }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.margins: Theme.settingsWindow.rowPadding
                    spacing: Theme.layout.spacing

                    PlainLabel {
                        Layout.fillWidth: true
                        text: hiddenRow.modelData.title
                        color: Theme.controls.labelColor
                        elide: Text.ElideRight
                    }
                    SettingsNote { text: hiddenRow.modelData.platformName }
                    SettingsButton {
                        text: qsTr("Unhide")
                        onClicked: root.errorText = Library.unhideGame(hiddenRow.modelData.id)
                    }
                }
            }
        }
    }

    SettingsSectionHeader { id: removedHeader; visible: !root.searching || root.removedGames.length > 0; text: qsTr("Removed games") }
    SettingsNote {
        visible: !root.searching
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
        text: Library.removedGames.length === 0
              ? qsTr("No removed games. \"Remove from Lattis\" in a game's menu takes it out for good.")
              : qsTr("Scans and syncs skip these. Put back lets the next scan or sync find one again.")
    }
    RowCard {
        visible: root.removedGames.length > 0

        Repeater {
            model: root.removedGames

            ColumnLayout {
                id: removedRow
                required property var modelData
                required property int index
                Layout.fillWidth: true
                spacing: 0

                SettingsDivider { visible: removedRow.index > 0 && Theme.settingsWindow.rowDividers }

                RowLayout {
                    Layout.fillWidth: true
                    Layout.margins: Theme.settingsWindow.rowPadding
                    spacing: Theme.layout.spacing

                    PlainLabel {
                        Layout.fillWidth: true
                        text: removedRow.modelData.title
                        color: Theme.controls.labelColor
                        elide: removedRow.modelData.kind === "rom" ? Text.ElideMiddle : Text.ElideRight
                    }
                    SettingsNote { text: removedRow.modelData.platformName }
                    SettingsButton {
                        text: qsTr("Put back")
                        onClicked: root.errorText = Library.restoreRemovedGame(removedRow.modelData.platform, removedRow.modelData.key)
                    }
                }
            }
        }
    }

    SettingsSectionHeader { id: tagsHeader; visible: !root.searching || root.tags.length > 0; text: qsTr("Tags") }

    RowLayout {
        visible: !root.searching
        Layout.fillWidth: true
        Layout.bottomMargin: Theme.layout.spacing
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
        Layout.bottomMargin: Theme.layout.spacing
        text: qsTr("There's already a tag called %1; tags are case-sensitive, so this adds another one.")
                  .arg(twin)
        color: Theme.controls.problemsText
        font.pixelSize: Theme.controls.descriptionFontSize
        wrapMode: Text.WordWrap
    }

    SettingsNote {
        visible: !root.searching && Library.tags.length === 0
        Layout.fillWidth: true
        text: qsTr("No tags yet. Add one here, or to a game in its settings.")
    }
    RowCard {
        visible: root.tags.length > 0

        GridLayout {
            id: tagGrid
            Layout.fillWidth: true
            flow: GridLayout.TopToBottom
            rows: Math.ceil(root.tags.length / 2)
            columnSpacing: Theme.settingsWindow.rowPadding
            rowSpacing: 0

            Repeater {
                model: root.tags

                ColumnLayout {
                    id: tagRow
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.alignment: Qt.AlignTop
                    spacing: 0

                    SettingsDivider { visible: tagRow.index % tagGrid.rows !== 0 && Theme.settingsWindow.rowDividers }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.margins: Theme.settingsWindow.rowPadding
                        spacing: Theme.layout.spacing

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
                            visible: root.renaming !== tagRow.modelData.name
                            Layout.fillWidth: true
                            text: tagRow.modelData.name
                            color: Theme.controls.labelColor
                            elide: Text.ElideRight
                        }
                        SettingsTextField {
                            id: nameField
                            visible: root.renaming === tagRow.modelData.name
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
                            visible: !tagRow.modelData.listed
                            text: qsTr("not in tags.toml")
                        }
                        SettingsNote {
                            text: tagRow.modelData.games === 1 ? qsTr("1 game")
                                                               : qsTr("%1 games").arg(tagRow.modelData.games)
                        }
                        SettingsButton {
                            leftPadding: (implicitHeight - Theme.controls.iconSize) / 2
                            rightPadding: leftPadding
                            iconPath: Icons.editLine
                            tip: qsTr("Rename %1").arg(tagRow.modelData.name)
                            onClicked: root.renaming = tagRow.modelData.name
                        }
                        SettingsButton {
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

            // An odd number: the right column's empty last place has the line
            // above it too, level with the left column's.
            SettingsDivider {
                visible: root.tags.length % 2 === 1 && root.tags.length > 1 && Theme.settingsWindow.rowDividers
                Layout.preferredWidth: 1
                Layout.alignment: Qt.AlignTop
            }
        }
    }

    RowLayout {
        visible: !root.searching
        Layout.fillWidth: true
        Layout.topMargin: Theme.layout.spacing
        spacing: Theme.layout.spacing

        SettingsNote {
            Layout.fillWidth: true
            text: Library.missingDefaultTags.length > 0
                  ? qsTr("Not in your tags: %1.").arg(Library.missingDefaultTags.join(", "))
                  : Metadata.hasIgdbKeys ? "" : qsTr("Add your IGDB keys in Settings → Metadata to suggest tags from IGDB.")
        }
        SettingsButton {
            text: qsTr("Suggest tags from IGDB")
            iconPath: Icons.search
            enabled: Metadata.hasIgdbKeys
            tip: qsTr("Look every game up on IGDB and review the tags that fit it before adding them")
            onClicked: root.suggestTagsFromIgdb()
        }
        SettingsButton {
            visible: Library.missingDefaultTags.length > 0
            text: qsTr("Add default tags")
            iconPath: Icons.add
            tip: Library.missingDefaultTags.length === 1 ? qsTr("Adds 1 tag")
                 : qsTr("Adds %1 tags").arg(Library.missingDefaultTags.length)
            onClicked: root.errorText = Library.addDefaultTags()
        }
    }

    RowCard {
        visible: !root.searching
        Layout.topMargin: Theme.layout.spacing * 2

        ColumnLayout {
            Layout.fillWidth: true
            Layout.margins: Theme.settingsWindow.rowPadding
            spacing: Theme.layout.spacing

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.layout.spacing

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0

                    Label {
                        text: qsTr("Colors")
                        color: Theme.controls.labelColor
                        font.pixelSize: Theme.controls.labelFontSize
                    }
                    SettingsNote {
                        Layout.fillWidth: true
                        text: qsTr("Saved to your colors, %1, so each set of colors can have its own. A tag remembers its place in this list, so changing a color here recolors every tag that uses it. Click a color to change or remove it; right-click to move it.")
                              .arg(Theme.activeFile("tags", "palette"))
                    }
                }
                SettingsButton {
                    visible: root.paletteCustomized
                    leftPadding: (implicitHeight - Theme.controls.iconSize) / 2
                    rightPadding: leftPadding
                    iconPath: Icons.close
                    tip: qsTr("Reset (remove from %1)").arg(Theme.activeFile("tags", "palette"))
                    onClicked: {
                        const token = Theme.nextResetToken()
                        Theme.resetValue("tags", "palette")
                        SettingUndo.offered(qsTr("%1 reset to default").arg(qsTr("Tag palette")), SettingUndo.resetLink(token))
                    }
                }
                SettingsButton {
                    text: qsTr("Edit in Colors")
                    tip: qsTr("The Tags section of Colors: text, outline and the circle behind the ×. Sizes and corners are in Style.")
                    onClicked: root.showColors("tags")
                }
            }

            ColorListEditor {
                id: paletteEditor
                Layout.fillWidth: true
                section: "tags"
                key: "palette"
                value: Theme.tags.palette
            }
        }
    }

    SettingsSectionHeader { id: problemsHeader; visible: !root.searching || root.problems.length > 0; text: qsTr("Problems") }
    SettingsNote {
        visible: !root.searching && root.libraryProblems.length === 0
        Layout.fillWidth: true
        text: qsTr("Nothing wrong in the library's files.")
    }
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
