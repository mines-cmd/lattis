pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// See docs/code/qml.md.
SettingsMenu {
    id: root

    pops: true

    signal chosen(string name)
    signal editTheme()

    readonly property int steamWaiting: Library.steamWaiting.length
    readonly property bool hasRomFolders: Library.platformSettings.some(p => (p.romFolders ?? []).length > 0)

    BulkLookupModel { id: missing }
    onAboutToShow: missing.reload()

    function openSubmenu() {
        for (let i = 0; i < count; ++i) {
            const item = itemAt(i)
            if (item?.subMenu === themes) {
                currentIndex = i
                themes.popup(item, item.width, 0)
            }
        }
    }

    component Entry: SettingsMenuItem {
        property string actionName
        keys: Actions.label(Actions.keys[actionName] ?? [])
        onTriggered: Qt.callLater(() => root.chosen(actionName))
    }

    SettingsMenuItem {
        iconPath: Icons.bell
        visible: General.bellPlace === "logo"
        text: qsTr("Notifications")
        trailing: Item {
            implicitWidth: Theme.notifications.menuBadgeWidth
            implicitHeight: Theme.notifications.countSize

            NotificationBadge {
                place: "menu"
                started: true
                ring: false
            }
        }
        onTriggered: Qt.callLater(() => root.chosen("notifications"))
    }
    SettingsMenuSeparator { visible: General.bellPlace === "logo" }
    Entry {
        actionName: "apply_steam_changes"
        iconPath: Icons.steamLine
        visible: root.steamWaiting > 0
        enabled: !GameRunner.closingSteam
        text: GameRunner.closingSteam ? qsTr("Closing Steam")
            : root.steamWaiting === 1 ? qsTr("Apply 1 Steam change")
            : qsTr("Apply %1 Steam changes").arg(root.steamWaiting)
    }
    SettingsMenuSeparator { visible: root.steamWaiting > 0 }
    Entry {
        actionName: "add_game"
        iconPath: Icons.add
        text: qsTr("Add game")
    }
    Entry {
        actionName: "look_up_missing"
        iconPath: Icons.searchEyeLine
        text: missing.missingCount > 0 ? qsTr("Look up missing info (%1)").arg(missing.missingCount)
                                       : qsTr("Look up missing info")
    }
    Entry {
        actionName: "scan_roms"
        iconPath: Icons.loopRightLine
        visible: root.hasRomFolders
        enabled: !Library.scanning
        text: Library.scanning ? qsTr("Scanning") : qsTr("Scan ROM folders now")
    }
    Entry {
        actionName: "sync_steam"
        iconPath: Icons.steamLine
        visible: SteamLibrary.configured
        enabled: !SteamLibrary.syncing
        text: SteamLibrary.syncing ? qsTr("Syncing Steam library") : qsTr("Sync Steam library")
    }
    SettingsMenuSeparator {}
    Entry {
        actionName: "overview"
        iconPath: Icons.book
        text: qsTr("Library overview")
    }
    Entry {
        actionName: "play_statistics"
        iconPath: Icons.barChartFill
        text: qsTr("Play statistics")
    }
    Entry {
        actionName: "gallery"
        iconPath: Icons.image
        text: qsTr("Gallery")
    }
    SettingsMenuSeparator {}
    SettingsMenu {
        id: themes
        pops: true
        title: qsTr("Theme")
        iconPath: Icons.brush
        checkColumn: true

        Instantiator {
            model: Theme.availableThemes
            delegate: SettingsMenuItem {
                required property string modelData
                text: modelData
                checked: modelData === Theme.activeTheme
                onTriggered: Theme.setTheme(modelData)
            }
            onObjectAdded: (index, object) => themes.insertItem(index, object)
            onObjectRemoved: (index, object) => themes.removeItem(object)
        }
        SettingsMenuSeparator {}
        SettingsMenuItem {
            text: qsTr("Edit theme")
            onTriggered: Qt.callLater(root.editTheme)
        }
    }
    Entry {
        actionName: "toggle_fullscreen"
        iconPath: Icons.fullscreenLine
        text: qsTr("Fullscreen")
    }
    Entry {
        actionName: "toggle_view"
        iconPath: General.view === "grid" ? Icons.viewList : Icons.layoutGrid
        text: General.view === "grid" ? qsTr("List view") : qsTr("Grid view")
    }
    Entry {
        actionName: "toggle_toolbar"
        iconPath: General.toolbar ? Icons.eyeCloseLine : Icons.eyeLine
        text: General.toolbar ? qsTr("Hide toolbar") : qsTr("Show toolbar")
    }
    Entry {
        actionName: "toggle_rail"
        iconPath: General.railHidden ? Icons.eyeLine : Icons.eyeCloseLine
        text: General.railHidden ? qsTr("Show rail") : qsTr("Hide rail")
    }
    SettingsMenuSeparator {}
    Entry {
        actionName: "back_up_library"
        iconPath: Icons.archiveLine
        text: qsTr("Back up library")
    }
    Entry {
        actionName: "back_up_saves"
        iconPath: Icons.save2Line
        text: qsTr("Back up saves")
    }
    Entry {
        actionName: "import_backup"
        iconPath: Icons.inboxUnarchiveLine
        text: qsTr("Import")
    }
    SettingsMenuSeparator {}
    Entry {
        actionName: "open_settings"
        iconPath: Icons.gear
        text: qsTr("Settings")
    }
    Entry {
        actionName: "show_shortcuts"
        iconPath: Icons.commandLine
        text: qsTr("Keyboard shortcuts")
    }
    Entry {
        actionName: "about"
        iconPath: Icons.informationLine
        text: qsTr("About Lattis")
    }
    SettingsMenuSeparator {}
    Entry {
        actionName: "quit"
        iconPath: Icons.shutDownLine
        text: qsTr("Quit")
    }
}
