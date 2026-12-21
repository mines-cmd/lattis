pragma ComponentBehavior: Bound
import QtQuick

// Puts the events that finish something under the notification center's Recent: an update that failed, Steam's or
// Heroic's changes written, a save backup made. (An update that finished and Lattis after its restart are added where
// the window already hears of them, and an Import's folders moved to the trash by the row that does it.) Not every
// toast goes in. Made after the first frame. See docs/code/qml.md.
Item {
    id: root

    // Updates that failed and weren't forgotten since, by id, so one failure is added once.
    property var failed: ({})
    // How many games waited for Steam and for Heroic when closing it started.
    property int steamWaited: 0
    property int heroicWaited: 0

    function failedUpdates() {
        const now = {}
        for (const u of Installer.updates) {
            if (u.state !== "failed")
                continue
            now[u.id] = true
            if (root.failed[u.id] === true)
                continue
            const info = u.kind === "emulator" ? Installer.emulators[u.id] : Installer.games[u.gameId]
            Notifications.addRecent({ kind: "failed", icon: "warning", title: qsTr("Couldn't update %1").arg(u.name),
                                      detail: info?.error ?? "" })
        }
        root.failed = now
    }

    Connections {
        target: Installer
        function onEmulatorsChanged() { root.failedUpdates() }
    }

    Connections {
        target: GameRunner
        function onClosingSteamChanged() {
            if (GameRunner.closingSteam) {
                root.steamWaited = Library.steamWaiting.length
            } else if (root.steamWaited > 0 && Library.steamWaiting.length === 0) {
                Notifications.addRecent({ kind: "steam", icon: "check",
                                          title: qsTr("Wrote Steam edits for %n game(s)", "", root.steamWaited),
                                          detail: qsTr("Steam started again") })
                root.steamWaited = 0
            }
        }
        function onClosingHeroicChanged() {
            if (GameRunner.closingHeroic) {
                root.heroicWaited = Library.heroicWaiting.length
            } else if (root.heroicWaited > 0 && Library.heroicWaiting.length === 0) {
                Notifications.addRecent({ kind: "heroic", icon: "check",
                                          title: qsTr("Wrote Heroic edits for %n game(s)", "", root.heroicWaited),
                                          detail: qsTr("Heroic closed") })
                root.heroicWaited = 0
            }
        }
    }

    Connections {
        target: GameSaves
        function onBackedUp(gameId, text, title, written) {
            if (!written)
                return
            Notifications.addRecent({ kind: "backup", icon: "save",
                                      title: qsTr("Backed up saves of %1").arg(Library.gameWithId(gameId).title ?? gameId),
                                      detail: text })
        }
    }
}
