pragma ComponentBehavior: Bound
import QtQuick

// Puts the events that finish something under the notification center's Recent: an update or install that failed, Steam's or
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

    // An update or an install that ended in an error; the same entry isn't added twice until it has been forgotten.
    function failedUpdates() {
        const now = {}
        const note = (id, title, info) => {
            now[id] = true
            if (root.failed[id] !== true)
                Notifications.addRecent({ kind: "failed", icon: "warning", title: title, detail: info?.error ?? "" })
        }
        const updating = new Set()
        for (const u of Installer.updates) {
            updating.add(u.id)
            if (u.state === "failed") {
                const info = u.kind === "emulator" ? Installer.emulators[u.id] : Installer.games[u.gameId]
                note(u.id, qsTr("Couldn't update %1").arg(u.name), info)
            }
        }
        for (const id of Object.keys(Installer.emulators)) {
            const info = Installer.emulators[id]
            if (info.state !== "failed" || updating.has(id))
                continue
            const name = Library.emulators.find(e => e.id === id)?.name ?? id
            note(id, qsTr("Couldn't install %1").arg(name), info)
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

    // A library or saves backup that was made, by hand or by the schedule. A failed scheduled one is under Needs you.
    Connections {
        target: Backups
        function onFinished(kind, path, error, scheduled) {
            if (error !== "" || (kind !== "library" && kind !== "saves"))
                return
            const what = kind === "library" ? qsTr("Backed up the library") : qsTr("Backed up saves")
            const size = Backups.last[kind]?.size ?? ""
            Notifications.addRecent({ kind: "backup", icon: "save",
                                      title: scheduled ? qsTr("%1 on schedule").arg(what) : what,
                                      detail: size })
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
