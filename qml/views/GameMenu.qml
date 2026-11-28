pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
SettingsMenu {
    id: root

    pops: true

    property var game: ({})
    property var games: []

    readonly property bool multi: games.length > 1
    readonly property string launcher: game.launcher ?? ""
    readonly property bool programGame: game.platform === "proton" || game.platform === "linux"
    readonly property bool installable: launcher !== "" && !programGame
    readonly property bool running: GameRunner.running.includes(game.id ?? "")
    readonly property bool installed: game.installed ?? true
    // An AppImage game's update: its Installer.games row, once the Installer is made (the menu opens after the first frame).
    readonly property var gameUpdate: !multi && game.platform === "linux" ? Installer.games[game.id] : undefined
    // An Epic game's update, which Legendary runs: its state, or "none".
    readonly property string epicUpdate: !multi && game.launcher === "heroic" && (game.installed ?? false)
                                         ? (game.steamUpdate ?? "none") : "none"
    readonly property bool updating:["downloading", "extracting", "installing"].includes(gameUpdate?.state ?? "")

    readonly property bool allFavorite: games.every(g => g.favorite)
    readonly property bool anyVisible: games.some(g => !g.hidden)
    readonly property bool emulatorChoosable: multi && (games[0].launcher ?? "") === "" && games[0].platform !== "linux"
                                              && games.every(g => g.platform === games[0].platform)
    readonly property var emulatorChoices: emulatorChoosable ? Library.emulatorChoices(games[0].platform).choices : []
    readonly property var linked: game.linked ?? []
    readonly property var sameGameChoices: !multi && game.id && linked.length === 0
                                           ? Library.sameGameCandidates(game.id) : []
    readonly property var managers: !multi && game.id ? Library.modManagersFor(game.id) : []
    readonly property bool linkable: game.platform === "steam" || game.platform === "proton" || game.platform === "linux"
    property var tagStates: ({})
    property var collectionStates: ({})
    readonly property var targets: multi ? games : (game.id ? [game] : [])
    readonly property bool inCollection: Library.collectionId !== ""

    signal chosen(string name)
    signal managerChosen(string id)
    signal failed(string text)
    signal newTagRequested(var ids)
    signal newCollectionRequested(var ids)

    onGamesChanged: {
        const states = {}
        for (const g of games) {
            for (const tag of g.tags)
                states[tag.name] = (states[tag.name] ?? 0) + 1
        }
        for (const name of Object.keys(states))
            states[name] = states[name] === games.length ? 1 : 2
        tagStates = states
        refreshCollections()
    }

    function ids() { return games.map(g => g.id) }
    function targetIds() { return targets.map(g => g.id) }

    function refreshCollections() {
        collectionStates = Library.collectionStates(targetIds())
    }
    onGameChanged: refreshCollections()
    Connections {
        target: Library
        function onCollectionsChanged() { root.refreshCollections() }
    }

    function toggleCollection(id) {
        const error = Library.setCollectionMembers(targetIds(), id, (collectionStates[id] ?? 0) !== 1)
        if (error !== "")
            failed(error)
        refreshCollections()
    }

    function syncSubmenus() {
        for (let i = 0; i < count; ++i) {
            const item = itemAt(i)
            if (item?.subMenu === tagsMenu || item?.subMenu === emulatorMenu)
                item.visible = multi
            if (item?.subMenu === emulatorMenu)
                item.enabled = emulatorChoosable
            if (item?.subMenu === sameGameMenu)
                item.visible = sameGameChoices.length > 0
        }
    }
    function openSubmenu(which) {
        const submenu = which === "emulator" ? emulatorMenu : which === "collections" ? collectionsMenu : tagsMenu
        for (let i = 0; i < count; ++i) {
            const item = itemAt(i)
            if (item?.subMenu === submenu) {
                currentIndex = i
                submenu.popup(item, item.width, 0)
            }
        }
    }
    onMultiChanged: syncSubmenus()
    onEmulatorChoosableChanged: syncSubmenus()
    onSameGameChoicesChanged: syncSubmenus()
    Component.onCompleted: syncSubmenus()

    function toggleTag(name) {
        const on = (tagStates[name] ?? 0) === 1
        const error = Library.retagGames(ids(), on ? [] : [name], on ? [name] : [])
        if (error !== "")
            failed(error)
        const states = Object.assign({}, tagStates)
        states[name] = on ? 0 : 1
        tagStates = states
    }

    function pinEmulator(id) {
        const error = Library.setGamesValue(ids(), "emulator", id)
        if (error !== "")
            failed(error)
    }

    component Entry: SettingsMenuItem {
        property string actionName
        keys: Actions.label(Actions.keys[actionName] ?? [])
        onTriggered: Qt.callLater(() => root.chosen(actionName))
    }
    component CollectionRow: Item {
        id: collectionRow

        required property var modelData
        readonly property int state: root.collectionStates[modelData.id] ?? 0

        implicitHeight: Theme.menu.itemHeight
        implicitWidth: collectionContent.implicitWidth + 20

        Rectangle {
            anchors.fill: parent
            radius: Theme.menu.itemRadius
            color: collectionHover.hovered ? Theme.controls.hover : "transparent"
        }
        RowLayout {
            id: collectionContent
            anchors.fill: parent
            anchors.leftMargin: Theme.menu.itemPadding
            anchors.rightMargin: Theme.menu.itemPadding
            spacing: Theme.menu.itemSpacing

            Item {
                implicitWidth: 16
                Layout.fillHeight: true
                Icon {
                    anchors.centerIn: parent
                    visible: collectionRow.state === 1
                    path: Icons.check
                    size: 16
                    color: Theme.controls.inputText
                }
                Rectangle {
                    anchors.centerIn: parent
                    visible: collectionRow.state === 2
                    width: 8
                    height: 2
                    color: Theme.controls.inputText
                }
            }
            PlainLabel {
                Layout.fillWidth: true
                Layout.fillHeight: true
                text: collectionRow.modelData.name
                color: Theme.controls.inputText
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }
        }
        HoverHandler {
            id: collectionHover
            cursorShape: Qt.PointingHandCursor
        }
        TapHandler {
            // After the tap: the change reloads the collections, which rebuilds these rows.
            onTapped: Qt.callLater(root.toggleCollection, collectionRow.modelData.id)
        }
    }
    component TagRow: Item {
        id: tagRow

        required property var modelData
        readonly property var tag: modelData
        readonly property int state: root.tagStates[tag.name] ?? 0

        implicitHeight: Theme.menu.itemHeight
        implicitWidth: tagContent.implicitWidth + 20

        Rectangle {
            anchors.fill: parent
            radius: Theme.menu.itemRadius
            color: tagHover.hovered ? Theme.controls.hover : "transparent"
        }
        RowLayout {
            id: tagContent
            anchors.fill: parent
            anchors.leftMargin: Theme.menu.itemPadding
            anchors.rightMargin: Theme.menu.itemPadding
            spacing: Theme.menu.itemSpacing

            Item {
                implicitWidth: 16
                Layout.fillHeight: true
                Icon {
                    anchors.centerIn: parent
                    visible: tagRow.state === 1
                    path: Icons.check
                    size: 16
                    color: Theme.controls.inputText
                }
                Rectangle {
                    anchors.centerIn: parent
                    visible: tagRow.state === 2
                    width: 8
                    height: 2
                    color: Theme.controls.inputText
                }
            }
            Rectangle {
                implicitWidth: 10
                implicitHeight: 10
                radius: height / 2
                color: Theme.tags.palette.length > 0 ? Theme.tags.palette[tagRow.tag.color % Theme.tags.palette.length]
                                                     : Theme.filters.chipBackground
            }
            Label {
                Layout.fillWidth: true
                Layout.fillHeight: true
                text: tagRow.tag.name
                color: Theme.controls.inputText
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }
        }
        HoverHandler {
            id: tagHover
            cursorShape: Qt.PointingHandCursor
        }
        TapHandler {
            // After the tap: the change reloads the tags, which rebuilds these rows.
            onTapped: Qt.callLater(root.toggleTag, tagRow.tag.name)
        }
    }

    Entry {
        actionName: "launch"
        iconPath: !root.installed && root.installable ? Icons.download
                : !root.installed && root.programGame ? Icons.fileSearchLine
                : Icons.playLargeLine
        visible: !root.multi
        text: root.running ? Theme.launchButton.runningLabel
            : root.installed ? Theme.launchButton.label
            : root.installable ? Theme.launchButton.installLabel
            : root.programGame ? qsTr("Locate")
            : Theme.launchButton.missingRomLabel
        enabled: !root.running && !root.updating && (root.installed || root.launcher !== "" || root.programGame)
    }
    Entry {
        actionName: "update_game"
        iconPath: Icons.download
        visible: !root.multi && ((root.gameUpdate?.updateVersion ?? "") !== "" || root.epicUpdate !== "none")
        enabled: root.epicUpdate !== "none" ? root.epicUpdate === "waiting" : !root.updating
        text: root.epicUpdate === "queued" ? qsTr("Queued")
            : root.epicUpdate === "downloading" ? qsTr("Updating")
            : root.epicUpdate === "waiting" ? qsTr("Update")
            : root.updating ? qsTr("Updating") : qsTr("Update to %1").arg(root.gameUpdate?.updateVersion ?? "")
    }
    SettingsMenuSeparator { visible: !root.multi }
    Entry {
        actionName: "toggle_favorite"
        iconPath: (root.multi ? root.allFavorite : (root.game.favorite ?? false)) ? Icons.starOffLine : Icons.starLine
        text: (root.multi ? root.allFavorite : (root.game.favorite ?? false)) ? qsTr("Remove from favorites")
                                                                             : qsTr("Add to favorites")
    }
    SettingsMenu {
        id: tagsMenu
        pops: true
        title: qsTr("Tags")
        iconPath: Icons.tagLine
        checkColumn: true

        Instantiator {
            model: root.multi ? Library.tags : []
            delegate: TagRow {}
            onObjectAdded: (index, object) => tagsMenu.insertItem(index, object)
            onObjectRemoved: (index, object) => tagsMenu.removeItem(object)
        }
        SettingsMenuSeparator {}
        SettingsMenuItem {
            text: qsTr("New tag")
            iconPath: Icons.add
            onTriggered: Qt.callLater(() => root.newTagRequested(root.ids()))
        }
    }
    SettingsMenu {
        id: collectionsMenu
        pops: true
        title: qsTr("Collections")
        iconPath: Icons.stackLine
        checkColumn: true

        Instantiator {
            model: Library.collections
            delegate: CollectionRow {}
            onObjectAdded: (index, object) => collectionsMenu.insertItem(index, object)
            onObjectRemoved: (index, object) => collectionsMenu.removeItem(object)
        }
        SettingsMenuSeparator { visible: Library.collections.length > 0 }
        SettingsMenuItem {
            text: qsTr("New collection")
            iconPath: Icons.add
            onTriggered: Qt.callLater(() => root.newCollectionRequested(root.targetIds()))
        }
    }
    SettingsMenu {
        id: statusMenu
        pops: true
        title: qsTr("Status")
        iconPath: Icons.flagLine
        checkColumn: true

        Instantiator {
            model: Library.statuses
            delegate: SettingsMenuItem {
                required property var modelData
                implicitHeight: Theme.menu.itemHeight
                text: modelData.name
                checked: root.targets.length > 0 && root.targets.every(g => (g.status || "none") === modelData.id)
                onTriggered: {
                    const error = Library.setGamesValue(root.targetIds(), "status",
                                                        modelData.id === "none" ? "" : modelData.id)
                    if (error !== "")
                        root.failed(error)
                }
            }
            onObjectAdded: (index, object) => statusMenu.insertItem(index, object)
            onObjectRemoved: (index, object) => statusMenu.removeItem(object)
        }
    }
    SettingsMenu {
        id: emulatorMenu
        pops: true
        title: root.emulatorChoosable ? qsTr("Emulator") : qsTr("Emulator (ROM games of one platform)")
        iconPath: Icons.gamepadLine
        checkColumn: true

        SettingsMenuItem {
            text: qsTr("Platform default")
            checked: root.multi && root.games.every(g => g.emulator === "")
            onTriggered: root.pinEmulator("")
        }
        Instantiator {
            model: root.emulatorChoices
            delegate: SettingsMenuItem {
                required property var modelData
                text: modelData.installed ? modelData.name : qsTr("%1 (not installed)").arg(modelData.name)
                checked: root.games.every(g => g.emulator === modelData.id)
                onTriggered: root.pinEmulator(modelData.id)
            }
            onObjectAdded: (index, object) => emulatorMenu.insertItem(index + 1, object)
            onObjectRemoved: (index, object) => emulatorMenu.removeItem(object)
        }
    }
    SettingsMenuSeparator { visible: !root.multi }
    Entry {
        actionName: "open_platform"
        iconPath: root.launcher === "steam" ? Icons.steamLine
                : root.launcher === "heroic" ? Icons.heroic : Icons.gamepadLine
        visible: !root.multi && root.game.platform !== "linux"
        text: root.launcher === "steam" ? qsTr("Open in Steam")
            : root.launcher === "heroic" ? qsTr("Open Heroic") : qsTr("Open emulator")
    }
    Entry {
        actionName: "open_folder"
        iconPath: Icons.folderOpenLine
        visible: !root.multi
        text: qsTr("Open game folder")
    }
    Entry {
        id: saveFolderEntry
        actionName: "open_save_folder"
        iconPath: Icons.folderUser
        visible: !root.multi && GameRunner.saveFolder(root.game.id ?? "") !== ""
        text: qsTr("Open save folder")
    }
    Instantiator {
        model: root.managers
        delegate: SettingsMenuItem {
            required property var modelData
            iconPath: Icons.puzzle
            text: qsTr("Open %1").arg(modelData.name)
            keys: root.managers.length === 1 ? Actions.label(Actions.keys.open_mod_manager ?? []) : ""
            onTriggered: Qt.callLater(() => root.managerChosen(modelData.id))
        }
        onObjectAdded: (index, object) => {
            for (let i = 0; i < root.count; ++i) {
                if (root.itemAt(i) === saveFolderEntry) {
                    root.insertItem(i + 1 + index, object)
                    break
                }
            }
        }
        onObjectRemoved: (index, object) => root.removeItem(object)
    }
    SettingsMenuSeparator { visible: !root.multi }
    Entry {
        actionName: "open_game_page"
        iconPath: Icons.arrowRight
        visible: !root.multi && General.view === "grid"
        text: qsTr("Open game page")
    }
    Entry {
        actionName: "play_history"
        iconPath: Icons.history
        visible: !root.multi
        text: qsTr("Play history")
    }
    Entry {
        actionName: "game_settings"
        iconPath: Icons.settings4Line
        visible: !root.multi
        text: qsTr("Properties")
    }
    Entry {
        actionName: "steam_properties"
        iconPath: Icons.steamLine
        visible: !root.multi && root.game.platform === "steam"
        text: qsTr("Steam properties")
    }
    Entry {
        actionName: "verify_files"
        iconPath: Icons.shieldCheckLine
        // Without Legendary (a Flatpak Heroic) there is nothing to run; Heroic's own game page has it.
        visible: !root.multi && root.launcher === "heroic" && root.installed && GameRunner.legendaryFound()
        enabled: root.epicUpdate === "none" || root.epicUpdate === "waiting"
        text: root.game.verifying ?? false ? qsTr("Verifying") : qsTr("Verify files")
    }
    Entry {
        actionName: "add_mod_manager"
        iconPath: Icons.puzzle
        visible: !root.multi && root.linkable
        text: qsTr("Add a mod manager")
    }
    SettingsMenu {
        id: sameGameMenu
        pops: true
        title: qsTr("Same game as")
        iconPath: Icons.link

        Instantiator {
            model: root.sameGameChoices
            delegate: SettingsMenuItem {
                required property var modelData
                text: qsTr("%1 (%2)").arg(modelData.title).arg(modelData.platformName)
                onTriggered: {
                    const error = Library.linkCopy(root.game.id, modelData.id)
                    if (error !== "")
                        root.failed(error)
                }
            }
            onObjectAdded: (index, object) => sameGameMenu.insertItem(index, object)
            onObjectRemoved: (index, object) => sameGameMenu.removeItem(object)
        }
    }
    SettingsMenuItem {
        iconPath: Icons.unlink
        visible: !root.multi && root.linked.length > 0
        text: root.linked.length !== 1 ? qsTr("Unlink")
            : qsTr("Unlink from %1").arg(root.linked[0].platformName !== root.game.platformName ? root.linked[0].platformName : root.linked[0].title)
        onTriggered: {
            const error = Library.unlinkCopy(root.game.id)
            if (error !== "")
                root.failed(error)
        }
    }
    SettingsMenuSeparator {}
    Entry {
        actionName: "hide_game"
        iconPath: (root.multi ? !root.anyVisible : (root.game.hidden ?? false)) ? Icons.eyeLine : Icons.eyeCloseLine
        text: (root.multi ? !root.anyVisible : (root.game.hidden ?? false)) ? qsTr("Unhide") : qsTr("Hide")
    }
    Entry {
        actionName: "uninstall_game"
        iconPath: Icons.deleteBin6Line
        visible: !root.multi && (root.game.platform === "steam" ? (root.game.steamUninstallable ?? false)
                                 : root.game.platform === "epic" ? root.installed : root.programGame)
        text: qsTr("Uninstall")
        danger: true
    }
}
