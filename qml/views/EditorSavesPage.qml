pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A tab of GameEditor; the editor keeps the state and reads these controls.
ColumnLayout {
    id: page

    required property var editor
    property alias autoBackupBox: autoBackupBox
    property alias noSavesSwitch: noSavesSwitch
    property bool loading: false
    // The found ones; the game's own are listed with them.
    readonly property var savePaths: (editor.saves.paths ?? []).filter(
        p => !editor.savePathsShown.some(own => {
            const a = editor.sameFolder(p), b = editor.sameFolder(own)
            return a === b || a.startsWith(b + "/")
        }))
    readonly property bool epicFolder: editor.saves.match === "epic"
    readonly property bool emulated: (editor.saves.emulator ?? "") !== ""
    readonly property bool matchShown: ((editor.saves.matched ?? "") !== "" || epicFolder)
                                       && !(editor.saves.fallback ?? false) && !emulated
    // Epic's own folder and an emulator's folders are used instead of the manifest, so choosing a manifest game would change nothing.
    readonly property bool canChangeMatch: (editor.saves.hasManifest ?? false) && !epicFolder && !emulated
    // The emulator's folders are listed only until one is added: the saved state still holds them while the new one waits for Save.
    readonly property bool foundShown: editor.backupGame && !savesPanel.empty
                                       && !(emulated && editor.savePathsShown.length > 0)
    // Rows past this many (the game's own count too) fold; the game's own never do.
    readonly property int foundOpen: Math.max(0, 3 - editor.savePathsShown.length)
    readonly property bool locationsShown: !editor.adding && (!editor.backupGame || !savesPanel.empty
                                                              || (savesPanel.emulator !== "" && !noSavesSwitch.checked))
    readonly property bool rowsShown: editor.savePathsShown.length > 0 || (foundShown && savePaths.length > 0)
                                      || !editor.backupGame
    readonly property real backupBytes: savesPanel.backups.reduce((sum, b) => sum + (b.bytes ?? 0), 0)
    readonly property string summary: !editor.backupGame ? ""
        : noSavesSwitch.checked ? qsTr("Skipped by backups")
        : savesPanel.backups.length > 0
            ? qsTr("%n backup(s), %1 in all", "", savesPanel.backups.length).arg(Library.sizeText(backupBytes))
        : savesPanel.empty ? qsTr("Nothing to back up yet")
        : qsTr("No backups yet")

    function matchText() {
        switch (editor.saves.match) {
        case "steam": return qsTr("found by its Steam ID")
        case "title": return qsTr("found by its title")
        case "chosen": return qsTr("the game you chose")
        case "epic": return qsTr("Epic's save folder")
        }
        return ""
    }

    // A setting: its name over what it does, the control at the right edge.
    component OptionRow: RowLayout {
        id: optionRow

        property alias text: optionLabel.text
        property alias note: optionNote.text
        property bool clickable: false
        default property alias control: controlSlot.data
        signal labelClicked()

        Layout.fillWidth: true
        spacing: 2 * Theme.layout.spacing

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Label {
                id: optionLabel
                Layout.fillWidth: true
                color: Theme.palette.text
                elide: Text.ElideRight

                HoverHandler { cursorShape: optionRow.clickable ? Qt.PointingHandCursor : Qt.ArrowCursor }
                TapHandler {
                    enabled: optionRow.clickable
                    onTapped: optionRow.labelClicked()
                }
            }
            Label {
                id: optionNote
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.gameEditor.hintColor
                font.pixelSize: Theme.gameEditor.hintFontSize
            }
        }
        Item {
            id: controlSlot
            implicitWidth: childrenRect.width
            implicitHeight: childrenRect.height
        }
    }

    // By index: committing one rewrites the list, which rebuilds the boxes.
    function keepPaths() {
        for (let i = 0; i < ownPaths.count; ++i) {
            if (!((ownPaths.itemAt(i) as PathField)?.keep() ?? true))
                return false
        }
        return true
    }
    function revertPaths() {
        for (let i = 0; i < ownPaths.count; ++i)
            (ownPaths.itemAt(i) as PathField)?.revert()
    }

    Layout.fillWidth: true
    Layout.fillHeight: false // as tall as its cards; layouts fill by default
    Layout.alignment: Qt.AlignTop
    spacing: Theme.gameEditor.cardSpacing

    ColumnLayout {
        visible: !page.editor.adding
        Layout.fillWidth: true
        spacing: 2

        Label {
            text: qsTr("Saves")
            color: Theme.gameEditor.headingColor
            font.pixelSize: Theme.gameEditor.pageHeadingFontSize
            font.weight: Theme.font.strongWeight
        }
        PlainLabel {
            visible: text !== ""
            text: page.summary
            color: Theme.gameEditor.hintColor
            font.pixelSize: Theme.gameEditor.hintFontSize
        }
    }

    SavesPanel {
        id: savesPanel
        visible: !page.editor.adding && page.editor.backupGame
        game: page.editor.game
        noSaves: noSavesSwitch.checked
        ownFolders: page.editor.savePathsShown.length
        changesPending: page.editor.dirtyTabs.some(d => d)
        onFailed: (title, error) => page.editor.failed(title, error)
        onUndoOffered: (text, link) => page.editor.undoOffered(text, link)
        onChooseRequested: page.editor.chooseSavesGame()
        onChooseFolderRequested: page.editor.folderPickerLoader.pickFor("saves")
    }

    EditorCard {
        visible: page.locationsShown
        cardSpacing: Theme.layout.spacing

        RowLayout {
            Layout.fillWidth: true
            Layout.bottomMargin: Theme.layout.spacingSmall
            spacing: Theme.layout.spacing

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 1

                Label {
                    text: qsTr("Save locations")
                    color: Theme.gameEditor.cardTitleColor
                    font.pixelSize: Theme.gameEditor.cardTitleFontSize
                    font.weight: Theme.font.strongWeight
                }
                Label {
                    Layout.fillWidth: true
                    text: page.editor.backupGame ? qsTr("Backups take every one. Open save folder opens the first.")
                                                 : qsTr("Open save folder opens the first.")
                    color: Theme.gameEditor.hintColor
                    font.pixelSize: Theme.gameEditor.hintFontSize
                    elide: Text.ElideRight
                }
            }
            SettingsButton {
                text: qsTr("Change match")
                flat: true
                visible: page.foundShown && page.canChangeMatch && !page.matchShown
                textColor: hovered ? foreground : Theme.controls.descriptionColor
                tip: qsTr("Choose which game in the Ludusavi list this one's saves are taken from")
                onClicked: page.editor.chooseSavesGame()
            }
            SettingsButton {
                text: qsTr("Add folder")
                outlined: true
                iconPath: Icons.add
                tip: qsTr("Add a folder the game saves in")
                onClicked: page.editor.folderPickerLoader.pickFor("saves")
            }
        }

        RowLayout {
            id: matchRow
            visible: page.foundShown && page.matchShown
            Layout.fillWidth: true
            spacing: Theme.layout.spacingSmall

            PlainLabel {
                visible: !page.epicFolder
                Layout.maximumWidth: matchRow.width / 2
                text: page.editor.saves.matched ?? ""
                color: Theme.palette.text
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                text: (page.epicFolder ? "" : "· ") + page.matchText()
                color: Theme.gameEditor.hintColor
                font.pixelSize: Theme.gameEditor.hintFontSize
                elide: Text.ElideRight
            }
            SettingsButton {
                text: qsTr("Change match")
                flat: true
                visible: page.canChangeMatch
                textColor: hovered ? foreground : Theme.controls.descriptionColor
                tip: qsTr("Choose which game in the Ludusavi list this one's saves are taken from")
                onClicked: page.editor.chooseSavesGame()
            }
        }

        ColumnLayout {
            visible: page.rowsShown
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            Repeater {
                model: page.foundShown ? page.savePaths.slice(0, page.foundOpen) : []

                PathField {
                    required property string modelData
                    Layout.fillWidth: true
                    Layout.minimumHeight: Theme.controls.inputHeight
                    path: page.editor.homeAbsolute(modelData)
                    fontSize: Theme.gameEditor.pathFontSize
                    iconPath: Icons.folder
                    keepTail: true
                    dimLead: true
                    badge: qsTr("Found")
                    divider: false
                    faintTools: true
                    onCopied: page.editor.message(qsTr("Copied"))
                }
            }
            Repeater {
                id: ownPaths
                model: page.editor.savePathsShown

                PathField {
                    id: ownPath
                    required property string modelData
                    Layout.fillWidth: true
                    Layout.minimumHeight: Theme.controls.inputHeight
                    path: page.editor.homeAbsolute(modelData)
                    fontSize: Theme.gameEditor.pathFontSize
                    iconPath: Icons.folder
                    keepTail: true
                    dimLead: true
                    badge: qsTr("Added")
                    divider: false
                    faintTools: true
                    onCopied: page.editor.message(qsTr("Copied"))
                    editable: true
                    kind: "any"
                    onCommitted: path => page.editor.changeSavePath(modelData, path)
                    removable: true
                    removeTip: qsTr("Remove this location")
                    onRemoved: page.editor.newSavePaths = page.editor.savePathsShown.filter(p => p !== ownPath.modelData)
                }
            }
            EditorHint {
                open: !page.editor.backupGame && page.editor.savePathsShown.length === 0
                text: qsTr("None yet. Open save folder opens the emulator's or the Proton prefix's folder.")
            }
            Unfold {
                id: moreFold
                visible: page.foundShown && (open || progress > 0)
                Layout.fillWidth: true
                spacing: Theme.layout.spacing

                Repeater {
                    model: page.foundShown ? page.savePaths.slice(page.foundOpen) : []

                    PathField {
                        required property string modelData
                        Layout.fillWidth: true
                        Layout.minimumHeight: Theme.controls.inputHeight
                        path: page.editor.homeAbsolute(modelData)
                        fontSize: Theme.gameEditor.pathFontSize
                        iconPath: Icons.folder
                        keepTail: true
                        dimLead: true
                        badge: qsTr("Found")
                        divider: false
                        faintTools: true
                        onCopied: page.editor.message(qsTr("Copied"))
                    }
                }
            }
            FoldFooter {
                visible: page.foundShown && page.savePaths.length > page.foundOpen
                Layout.fillWidth: true
                // Out to the card's edges and its bottom, where the divider and the wash run full width.
                Layout.leftMargin: -Theme.gameEditor.cardPadding
                Layout.rightMargin: -Theme.gameEditor.cardPadding
                Layout.bottomMargin: -Theme.gameEditor.cardPadding
                cornerRadius: Math.max(0, Theme.gameEditor.cardRadius - Theme.gameEditor.cardBorderWidth)
                open: moreFold.open
                text: moreFold.open ? qsTr("Show fewer") : qsTr("%n more", "", page.savePaths.length - page.foundOpen)
                onClicked: moreFold.open = !moreFold.open
            }
        }
    }

    EditorCard {
        visible: !page.editor.adding && page.editor.backupGame

        // First, since it decides whether the row below applies.
        OptionRow {
            text: qsTr("This game has no saves")
            note: qsTr("Backups skip it, and the Library overview doesn't count it as never backed up.")
            clickable: true
            onLabelClicked: noSavesSwitch.toggle()

            SettingsSwitch { id: noSavesSwitch }
        }
        SettingsDivider {
            Layout.leftMargin: -Theme.gameEditor.cardPadding
            Layout.rightMargin: -Theme.gameEditor.cardPadding
        }
        // Dimmed, not swapped for a note, so the card keeps its height.
        OptionRow {
            id: autoRow
            enabled: !noSavesSwitch.checked
            opacity: noSavesSwitch.checked ? Theme.controls.skippedOpacity : 1
            Behavior on opacity { enabled: Motion.fades && !page.loading; MotionNumber { fade: true } }
            text: qsTr("Backup when the game closes")
            note: qsTr("To the folder in Settings, Library, Game saves.")

            Label {
                id: widest
                visible: false
                text: qsTr("Platform default (%1)").arg(qsTr("off"))
            }
            SettingsComboBox {
                id: autoBackupBox
                width: autoBackupBox.leftPadding + autoBackupBox.rightPadding + Math.ceil(widest.implicitWidth)
                model: [qsTr("Platform default (%1)").arg(page.editor.game.platformAutoBackup ? qsTr("on") : qsTr("off")),
                        qsTr("On"), qsTr("Off")]
            }
        }
    }

    EditorCard {
        title: qsTr("Mod managers")
        visible: page.editor.managerGame
        actions: Row {
            spacing: Theme.layout.spacing

            EditorTextAction {
                id: linkAction
                visible: page.editor.unlinkedManagers.length > 0
                text: qsTr("Link")
                iconPath: Icons.link
                tip: qsTr("Link a mod manager you already added")
                onClicked: page.editor.managerMenuItem.toggle(linkAction, 0, linkAction.height)
            }
            EditorTextAction {
                text: qsTr("Add")
                iconPath: Icons.add
                tip: qsTr("Add a mod manager for this game")
                onClicked: page.editor.addModManagerRequested(page.editor.game.id)
            }
        }

        Label {
            visible: page.editor.linkedManagers.length === 0
            Layout.fillWidth: true
            text: qsTr("No mod manager is linked to this game.")
            color: Theme.gameEditor.hintColor
            wrapMode: Text.WordWrap
        }
        Repeater {
            model: page.editor.linkedManagers

            RowLayout {
                id: managerRow
                required property var modelData
                Layout.fillWidth: true
                spacing: Theme.controls.controlSpacing

                Item {
                    Layout.preferredWidth: Theme.controls.iconSize
                    Layout.preferredHeight: Theme.controls.iconSize

                    Image {
                        anchors.fill: parent
                        visible: status === Image.Ready
                        source: managerRow.modelData.icon
                        sourceSize.width: parent.width * 2
                        sourceSize.height: parent.height * 2
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        mipmap: true
                    }
                    Icon {
                        anchors.centerIn: parent
                        visible: managerRow.modelData.icon === ""
                        path: Icons.puzzle
                        size: parent.width
                        color: Theme.controls.inputText
                    }
                }
                PlainLabel {
                    Layout.fillWidth: true
                    text: managerRow.modelData.name
                    color: Theme.controls.inputText
                    elide: Text.ElideRight
                }
                Label {
                    text: managerRow.modelData.proton ? qsTr("Proton") : qsTr("Native")
                    color: Theme.controls.descriptionColor
                    font.pixelSize: Theme.controls.descriptionFontSize
                }
                ListButton {
                    flat: true
                    iconPath: Icons.close
                    textColor: hovered ? foreground : Theme.controls.descriptionColor
                    tip: qsTr("Unlink from this game")
                    onClicked: page.editor.setManagerLinked(managerRow.modelData.id, false)
                }
            }
        }
        Label {
            Layout.fillWidth: true
            text: qsTr("Linking or unlinking a mod manager waits for Save.")
            color: Theme.gameEditor.hintColor
            font.pixelSize: Theme.gameEditor.hintFontSize
            wrapMode: Text.WordWrap
        }
    }
}
