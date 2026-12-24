pragma ComponentBehavior: Bound
import QtQuick

// What the LATTIS_* hooks call (src/app/testhooks.cpp). Main.qml makes it only for a run that has one.
Item {
    id: root

    // The parts of Main.qml the hooks reach, given by its testHooks().
    required property var window
    required property var rail
    required property var toolbar
    required property var editorLoader
    required property var statsPage
    required property var overviewPage
    required property var galleryPage
    required property var setupGuide
    required property var toast
    required property var addDialog

    // "1" opens the dialog as "+" does; ";"-joined steps then act on it: "search=<text>", "view=<games|all>",
    // "down=<rows>", "focus".
    function addDialogForScreenshot(spec) {
        window.addGame()
        for (const step of spec.split(";"))
            addDialog.item?.stepForScreenshot(step)
    }

    function epicInstallDialog(spec) {
        const [id, ...view] = spec.split("/")
        window.askEpicInstall(Library.gameWithId(id), view.join("/"))
    }

    function dragPlatformForScreenshot(spec) {
        const [id, offset] = spec.split(":")
        rail.dragForScreenshot(false, id, parseInt(offset))
    }

    function dragPinForScreenshot(spec) {
        const [id, offset] = spec.split(":")
        rail.dragForScreenshot(true, id, parseInt(offset))
    }

    function dragToolbarForScreenshot(spec) {
        const [name, offset] = spec.split(":")
        toolbar.dragForScreenshot(name, parseInt(offset))
    }

    function dragPlatformInSettings(spec) {
        const [id, offset] = spec.split(":")
        window.settingsWindow.dragPlatformForScreenshot(id, parseInt(offset))
    }

    function themeDialogInSettings(kind) {
        window.settingsWindow.themeDialogForScreenshot(kind)
    }

    function problemsInSettings() {
        window.settingsWindow.openProblemsForScreenshot()
    }

    // ","-joined kinds, all made to the game selected at the start.
    function makeUndoableChange(kinds) {
        const game = window.browser.currentGame
        for (const kind of kinds.split(",")) {
            switch (kind) {
            case "hide": window.hideGame(game); break
            case "save": Library.saveGame(game.id, { description: "Changed for the screenshot" }); break
            case "delete_game": Library.removeGame(game.id, true); break
            case "delete_tag": Library.removeTag(game.tags[0].name); break
            case "move_platform": Library.movePlatform(Library.platforms[1].id, -1); break
            }
        }
    }

    function collectionMenuForScreenshot(which) {
        window.browser.collectionMenuForScreenshot(which)
    }

    function collectionDialogForScreenshot(id) {
        window.browser.askCollection(id === "new" || id === "save" ? id : "edit", id, [])
    }

    function playHistoryForScreenshot(id) {
        window.browser.selectGame(id)
        window.openPlayHistory(window.browser.currentGame)
    }

    // "1" opens the page; "viewer" or "viewer/<n>" also opens the n-th item (the first), "menu" the first tile's menu; ";"-joined "filter:<section>=<keys>" and "panel" set filters and open the narrow window's panel.
    function galleryForScreenshot(spec) {
        window.setGalleryOpen(true)
        galleryPage.item.autoOpen = spec
    }

    // "edit" also turns on edit mode; "edit/<card>:<dx>:<dy>" shows that card held and dragged that far. "saves" unfolds
    // the Save backups card, "saves/<key>" also opens that key's row, ";export[=newest,nostrangers]" opens its export dialog, and ";place=<n|last>", ";folded" and ";cycle" are
    // in OverviewPage.savesForScreenshot().
    function overviewForScreenshot(mode) {
        window.setOverviewOpen(true)
        if (mode.startsWith("edit"))
            overviewPage.item.editForScreenshot(mode.split("/")[1] ?? "")
        else if (mode.startsWith("saves"))
            overviewPage.item.savesForScreenshot(mode)
        else if (mode.startsWith("all/")) {
            viewAllPress.mode = mode.slice("all/".length)
            viewAllPress.start()
        }
    }

    // After the page has faded in, as a click would come: pressed with it, the page wasn't open yet.
    Timer {
        id: viewAllPress
        property string mode
        interval: 1500
        onTriggered: root.overviewPage.item.allRecentRequested(viewAllPress.mode)
    }

    function statsForScreenshot(spec) {
        window.setStatsOpen(true)
        const [period, suffix] = spec.split("/")
        const parts = period.split("-")
        if (parts.length === 2)
            statsPage.item.pick(parseInt(parts[0]), parseInt(parts[1]))
        else if (/^\d{4}$/.test(period))
            statsPage.item.pickYear(parseInt(period))
        if (suffix === "picker")
            statsPage.item.pickerPending = true
    }

    // "<group by>" groups the grid; "/collapse=<group>[,<group>]" collapses those groups, as a header click would.
    function gridGroupsForScreenshot(spec) {
        const [grouping, ...options] = spec.split("/")
        // Set straight away rather than through switchView, whose snapshot fade would still show in the screenshot.
        if (!window.gridView)
            General.setView("grid")
        Library.groupBy = grouping
        const collapse = options.find(option => option.startsWith("collapse="))?.slice("collapse=".length) ?? ""
        for (const group of collapse.split(",").filter(group => group !== "")) {
            // Through the group's first game, not toggleGroup: a group the data dir kept collapsed stays collapsed.
            for (let row = 0; row < Library.rowCount(); ++row) {
                if (Library.groupAt(row) === group) {
                    Library.collapseGroupAt(row + 1)
                    break
                }
            }
        }
    }

    function selectGame(id) {
        window.browser.selectGame(id)
    }

    function scrollList(pixelsPerSecond) {
        window.browser.scrollThrough(pixelsPerSecond)
    }

    function selectAndLaunch(id) {
        window.browser.selectGame(id)
        window.launch(Library.gameAt(Library.rowOfGame(id)))
    }

    function openSetupAt(n) {
        const step = parseInt(n) - 1
        const pending = Library.setupPending
        window.openSetup(step)
        if (pending && step === setupGuide.item.doneStep)
            setupGuide.item.finish()
    }

    function emulatorNotesForScreenshot(mode) {
        const notes = qsTr("## Highlights\n\n- Faster shader compilation\n- Fixed crash on startup with some controllers\n- New **Vulkan** renderer option\n\nSee the [full changelog](https://example.com).")
        window.emulatorUpdated("Eden", "v0.2.1", notes, "eden")
        if (mode === "many")
            window.emulatorUpdated("DuckStation", "0.1-9000", "", "duckstation")
        if (mode !== "toast")
            window.openEmulatorNotes()
    }

    // "<n>[/fan][/close][/clear][/details][/height=<px>]": the first n of these messages (repeated, numbered, past the eighth), the last one in front;
    // "<kind>,<kind>…" instead of n pushes a sample of each ("tiny", "long", "info" or "plain", "success", "error", "fix", "short",
    // "loading", "undo", "undo2", and the actions': "backup", "backupall", "nosaves", "limit", "added",
    // "installed", "copied", "closed", "prefix"); "fan" holds the stack fanned out; "close" shows the front one's close button, as the
    // pointer on it would; "details" opens the front one's details, as "Show" would.
    function toastsForScreenshot(spec) {
        const [which, ...views] = spec.split("/")
        const link = text => ({ text, run: () => {} })
        const act = description => window.toastAction(description)
        const messages = [
            ["Hidden Hades", { text: "Undo", isUndo: true, run: () => {} }],
            ["Install Azahar to play Pokémon Ultra Sun", link("Emulators")],
            ["Mario Tennis Aces added", null],
            ["Update available for Eden: v0.2.1", link("Review")],
            ["Everything is up to date", null],
            ["Backed up Celeste saves", null],
            ["Proton 9.0-4 installed", null],
            ["Steam library refreshed", null],
        ]
        const kinds = {
            // A word, and a sentence that wraps at the widest a toast gets.
            tiny: { text: "Copied" },
            long: { text: "Looked up 12 new games, and found covers, descriptions and release dates for most of them in your library" },
            info: { text: "Mario Tennis Aces added" },
            plain: { text: "Mario Tennis Aces added" },
            success: { text: "Looked up 12 new games", kind: "success", action: link("Review") },
            // Too long for one line, so the title and "Show"; "fix" has a button for the dialog too.
            error: {
                text: "Couldn't launch Hades",
                details: "Steam didn't close within 30 seconds; nothing was applied, and Hades wasn't launched",
                kind: "error"
            },
            fix: {
                text: "Couldn't launch Pokémon Ultra Sun",
                details: "Install Azahar or Citra to play Pokémon Ultra Sun",
                kind: "error",
                action: link("Emulators")
            },
            // Fits one line, so it shows as it is.
            short: { text: "Couldn't open the folder", details: "Steam's folder isn't found", kind: "error" },
            loading: { text: "Looking up new games: 3 of 12", kind: "loading" },
            // Two Undo toasts, as two changes in a row make.
            undo: { text: "Hidden Hades", action: { text: "Undo", isUndo: true, run: () => {} } },
            undo2: { text: "Hidden Pikmin 4", action: { text: "Undo", isUndo: true, run: () => {} } },
            // The toasts with an action from a description, through Main.qml's own turning of it into one.
            backup: { text: "Backed up Hades's saves", action: act({ kind: "openPath", path: "/tmp" }) },
            backupall: { text: "Backed up the saves of 3 games.", action: act({ kind: "openPath", path: "/tmp" }) },
            nosaves: {
                text: "No saves found for Hades", kind: "error",
                details: "No saves found for Hades. Its Wine prefix isn't covered.",
                action: act({ kind: "editGame", gameId: "hades", tab: 3 })
            },
            limit: {
                text: "Couldn't back up Hades's saves", kind: "error",
                details: "Skipped Hades's saves backup: they come to 2048 MB, over the limit",
                action: act({ kind: "settings", category: "library", item: "saves" })
            },
            added: { text: "Vortex added", action: { text: "Show", run: () => {} } },
            installed: { text: "Fez installed", action: act({ kind: "play", gameId: "epic-fez" }) },
            copied: { text: "Fez copied; paste it in Heroic's search", action: act({ kind: "openHeroic" }) },
            closed: {
                text: "Couldn't launch Hades", kind: "error", details: "Ryubing closed right away",
                action: act({ kind: "openLog", path: "/tmp" })
            },
            prefix: { text: "Hades's prefix moved", action: act({ kind: "openPath", path: "/tmp" }) },
        }
        const count = parseInt(which)
        if (isNaN(count)) {
            // `none` pushes nothing: for `/details` on a toast something else made.
            for (const kind of which.split(",")) {
                if (kinds[kind])
                    toast.push(kinds[kind])
            }
        } else {
            for (let i = 0; i < count; ++i) {
                const [text, action] = messages[i % messages.length]
                toast.show(i < messages.length ? text : text + " " + (i + 1), action)
            }
        }
        // "height=<px>" sizes the window, below its usual minimum too.
        const height = views.find(v => v.startsWith("height="))
        if (height) {
            window.minimumHeight = 0
            window.height = parseInt(height.slice(7))
        }
        toast.heldOpen = views.includes("fan")
        toast.heldHover = views.includes("close")
        // "clear" presses Clear all once the others have arrived.
        if (views.includes("clear"))
            Qt.callLater(() => toast.clearAll())
        if (views.includes("details"))
            toast.showDetails(toast.live[toast.live.length - 1])
    }

    function openFindRomFoldersForScreenshot(path) {
        setupGuide.item?.page?.openFindDialogForScreenshot?.(path)
    }

    function expandSetupRowForScreenshot(platformId) {
        setupGuide.item?.page?.expandForScreenshot?.(platformId)
    }

    function testMetadataKeyForScreenshot() {
        setupGuide.item?.page?.testForScreenshot?.()
    }

    // The screenshot hook's "<game id>[/general|images|launch|saves]".
    function selectAndEdit(spec) {
        const [id, tab] = spec.split("/")
        window.browser.selectGame(id)
        window.editGame(id, Math.max(0, ["general", "images", "launch", "saves"].indexOf(tab)))
    }

    // ";"-joined steps on the editor's prefix, 600 ms apart: "show" (scrolls to the end), "pick=<folder>",
    // "reset", "copy", "asis", "share", "proton=<version>", "save", "apply" (Close Steam and apply), "move",
    // "keep", "cancel", "launch=<game id>", "manager=<mod manager id>".
    function prefixStepsInEditor(spec) {
        prefixSteps.queue = spec.split(";")
        prefixSteps.start()
    }

    Timer {
        id: prefixSteps
        property var queue: []
        interval: 600
        repeat: true
        triggeredOnStart: true
        onTriggered: {
            const editor = root.editorLoader.item
            if (queue.length === 0 || !editor) {
                stop()
                return
            }
            const step = queue[0]
            queue = queue.slice(1)
            editor.prefixStep(step)
        }
    }

    function prefixFolderInSettings(path) {
        window.settingsWindow.pickPrefixFolderForScreenshot(path)
    }

    // ";"-joined steps on the Proton page's "Move them here" dialog, 600 ms apart: "open", "tick=<game id>"
    // (ticks or unticks), "search=<text>", "move", "cancel" (the footer's Cancel), "expand=<game id>" (opens or closes a skipped game's
    // details), "wait".
    function prefixMoveInSettings(spec) {
        prefixMoveSteps.queue = spec.split(";")
        prefixMoveSteps.start()
    }

    Timer {
        id: prefixMoveSteps
        property var queue: []
        interval: 600
        repeat: true
        triggeredOnStart: true
        onTriggered: {
            if (queue.length === 0) {
                stop()
                return
            }
            const step = queue[0]
            queue = queue.slice(1)
            root.window.settingsWindow.prefixMoveStepForScreenshot(step)
        }
    }

    function prefixBatchForScreenshot(ids) {
        Library.movePrefixes(ids.split(","))
    }

    function lookUpInEditor() {
        editorLoader.item?.lookUp()
    }

    // "hide" and "remove" open those dialogs of Properties, "menu" its Remove button's menu.
    function removeInEditor(what) {
        editorLoader.item?.removeForScreenshot(what)
    }

    function uninstallInEditor() {
        editorLoader.item?.uninstall()
    }

    // ";"-joined steps on the Proton uninstall dialog, 600 ms apart: "files" and "prefix" (tick those
    // boxes), "run" (the footer's button), "wait".
    function uninstallStepsInEditor(spec) {
        uninstallSteps.queue = spec.split(";")
        uninstallSteps.start()
    }

    Timer {
        id: uninstallSteps
        property var queue: []
        interval: 600
        repeat: true
        triggeredOnStart: true
        onTriggered: {
            const editor = root.editorLoader.item
            if (queue.length === 0 || !editor) {
                stop()
                return
            }
            const step = queue[0]
            queue = queue.slice(1)
            editor.uninstallStep(step)
        }
    }

    function tabInEditor(tab) {
        if (editorLoader.item)
            editorLoader.item.tab = tab
    }

    function copyChangesInEditor(spec) {
        const editor = editorLoader.item
        if (!editor)
            return
        for (const part of spec.split(",")) {
            const [op, id] = part.split(":")
            if (op === "link")
                editor.addCopy(id)
            else if (op === "unlink")
                editor.toggleCopyUnlink(id)
            else if (op === "main")
                editor.setCopyMain(id)
        }
    }

    function mediaFoldersInEditor() {
        editorLoader.item?.openMediaFolders()
    }

    function installDialogForScreenshot() {
        if (window.gridView)
            window.browser.openInstallDialog()
        else
            window.details?.openInstallDialog()
    }

    function logoForScreenshot(mode) {
        window.details?.logoForScreenshot(mode)
    }

    function gameMenuForScreenshot(spec) {
        const [id, submenu] = spec.split("/")
        if (id === "page" && window.gridView)
            window.browser.openPanelMenu()
        else if (id === "page")
            window.details?.openMenu()
        else
            window.browser.openMenu(Library.rowOfGame(id))
        if (submenu !== undefined)
            window.browser.openMenuSubmenu(submenu)
    }

    function gamePageMenuForScreenshot(spec) {
        const [place, submenu] = spec.split("/")
        if (window.gridView)
            window.browser.pageMenuForScreenshot(place === "chips" ? "grid_chips" : "grid_panels")
        else
            window.details?.pageMenuForScreenshot(place, submenu)
    }

    function clipForScreenshot(spec) {
        window.details?.clipForScreenshot(spec)
    }

    function searchForScreenshot(text) {
        window.browser.searchForScreenshot(text)
    }

    function selectGamesForScreenshot(ids) {
        window.browser.selectGames(ids.split(","))
    }

    function platformMenuForScreenshot(id) {
        rail.openPlatformMenuForScreenshot(id)
    }

    function pinMenuForScreenshot(spec) {
        rail.openPinMenuForScreenshot(spec)
    }

    function railMenuForScreenshot(which) {
        if (which === "friends")
            rail.openStatusMenuForScreenshot()
        else
            rail.openRailMenu(rail.height / 2)
    }

    // "<needs>,<updates>,<imports>": the bell's badge as if that many waited; "-" keeps the real number.
    function notificationsForScreenshot(spec) {
        const parts = spec.split(",")
        const count = text => text === undefined || text === "-" ? -1 : Number(text)
        Notifications.setSample(count(parts[0]), count(parts[1]), count(parts[2]))
    }

    // Opens the notification center (at once, as the shortcut does); "/"-separated options: `animate` opens it as a
    // click does, `expand` opens the "N updates" group, `menu` opens the first update's menu, `appmenu` opens the Lattis card's menu, `importmenu` the first Import row's, `backupfail` fakes two scheduled backup items, `crashed` fakes the "closed unexpectedly" item, `reveal` shows what shows on hover (the dots, the crosses).
    function notificationCenterForScreenshot(spec) {
        const options = spec.split("/")
        window.toggleNotifications(options.includes("animate"))
        const popover = window.notificationsPopover()
        if (options.includes("appdownloading"))
            popover.sample = { appState: "downloading", appProgress: 0.42 }
        if (options.includes("appready"))
            popover.sample = { appState: "ready", appProgress: 1 }
        if (options.includes("needs")) {
            popover.sample = {
                steam: [{ id: "a", title: "Hades", changes: "launch options" }, { id: "b", title: "Celeste", changes: "launch options" }],
                heroic: [{ id: "c", title: "Fortnite", changes: "launch options" }],
                readOnly: qsTr("A newer Lattis saved this library. Changes here won't be saved."),
                problems: [{ message: "x", path: "library/games/zz-broken.toml", line: 1, file: "library/games/zz-broken.toml",
                             text: "Error while parsing key-value pair: expected '=', saw 'i'" }]
            }
        }
        if (options.includes("backupfail")) {
            popover.sample = {
                steam: [], heroic: [], readOnly: "", problems: [],
                backups: [{ key: "failed:library", kind: "library", title: qsTr("Scheduled library backup failed"),
                            detail: qsTr("Not enough room on Backup drive: needs 1.2 GB"), retry: true },
                          { key: "folder:saves", kind: "saves", title: qsTr("Saves backups are waiting for /run/media/me/usb/lattis-backups"),
                            detail: qsTr("Plug the drive in, or pick another folder."), retry: false }]
            }
        }
        if (options.includes("crashed")) {
            popover.sample = { steam: [], heroic: [], readOnly: "", problems: [], backups: [],
                               crashed: "lattis-20261222-143005.log" }
        }
        if (options.includes("reveal"))
            popover.revealAll = true
        if (options.includes("importmenu"))
            Qt.callLater(() => popover.importMenuForScreenshot())
        if (options.includes("appmenu"))
            Qt.callLater(() => popover.appMenuForScreenshot())
        if (options.includes("crashmenu"))
            Qt.callLater(() => popover.crashMenuForScreenshot())
        if (options.includes("expand") || options.includes("menu"))
            popover.expanded = true
        if (options.includes("menu"))
            Qt.callLater(() => popover.menuForScreenshot())
    }

    // "<which>[/<option>]": the dialog a notification center entry point opens. `app`: Lattis's (What's new on its
    // card), `one[=<id>]`: one update's (the first with notes unless an id is given), `all`: every waiting update's,
    // with `expand` (the first row with notes, or `expand=<id>`) unfolding a row, `showall` lifting the cap on Lattis's
    // notes, `scroll=<pixels>` scrolling the window, `one/update` pressing Update in the one, `recent`: the newest Recent entry with notes.
    function releaseNotesForScreenshot(spec) {
        const options = spec.split("/")
        const [which, id] = options[0].split("=")
        if (which === "app") {
            window.showReleaseNotes("app", null)
        } else if (which === "one") {
            const update = Installer.updates.find(u => id ? u.id === id : (u.notes ?? "").trim() !== "")
            if (update)
                window.showReleaseNotes("one", update)
            // Presses Update: the window closes and the notification center opens with the update running.
            if (update && options.includes("update")) {
                window.updatesDialogItem().handOff([update.id], false)
                window.updatesDialogItem().close()
            }
        } else if (which === "all") {
            window.showReleaseNotes("all", null)
            const expand = options.find(o => o.startsWith("expand"))
            const dialog = window.updatesDialogItem()
            if (expand !== undefined)
                dialog.openId = expand.split("=")[1] ?? dialog.rows.find(r => (r.notes ?? "").trim() !== "")?.id ?? ""
            if (options.includes("showall") && dialog.prefaceItem)
                dialog.prefaceItem.showAll = true
            const scroll = options.find(o => o.startsWith("scroll="))
            if (scroll !== undefined)
                Qt.callLater(() => dialog.scrollForScreenshot(Number(scroll.split("=")[1])))
        } else if (which === "recent") {
            const entry = Notifications.recent.find(r => r.notes !== "" && r.notesRef !== "")
            if (entry)
                window.showReleaseNotes("recent", { id: entry.id, notesRef: entry.notesRef, notes: entry.notes,
                                                    notesUrl: entry.notesUrl, when: Notifications.when(entry.at) })
        }
    }

    function toolbarMenuForScreenshot() {
        toolbar.openMenu(toolbar.width / 2, toolbar.height)
    }

    function appMenuForScreenshot(mode) {
        rail.openMenu()
        if (mode !== "menu")
            rail.openSubmenuForScreenshot(mode)
    }

    function detailedLookupInEditor(name) {
        editorLoader.item?.openDetailedLookup(name === "1" ? "" : name, name !== "1")
    }

    function useDetailedLookupInEditor() {
        editorLoader.item?.useDetailedLookup()
    }

    function browseArtInEditor(kind) {
        editorLoader.item?.browseArt(kind)
    }

    function openBulkLookupForScreenshot(mode, replace, size) {
        window.openBulkLookup(window, mode.startsWith("tags"))
        if (replace)
            window.bulkLookupWindow.setReplaceExisting(true)
        const wh = size.split("x")
        if (wh.length === 2) {
            window.bulkLookupWindow.width = Number(wh[0])
            window.bulkLookupWindow.height = Number(wh[1])
        }
        const [action, ids] = mode.split(":")
        if (action.endsWith("look_up") && ids)
            window.bulkLookupWindow.lookUpOnly(ids.split(","))
        else if (action.endsWith("look_up"))
            window.bulkLookupWindow.lookUp()
    }

    function bulkFilterForScreenshot(state) {
        window.bulkLookupWindow?.filterResults(state)
    }

    function bulkTagsForScreenshot(search) {
        window.bulkLookupWindow?.openTags(search)
    }

    // A date field to try the calendar on.
    function dateFieldForScreenshot(spec) {
        const parts = spec.split("/")
        dateFieldHost.active = true
        dateFieldHost.y = parts.includes("bottom") ? window.height - dateFieldHost.height - 40 : 80
        const when = parts[0].match(/^(\d+)-(\d+)-(\d+) (\d+):(\d+)$/)
        if (when)
            dateFieldHost.item.field.value = new Date(+when[1], +when[2] - 1, +when[3], +when[4], +when[5])
        const limit = parts.find(part => part.startsWith("max="))?.slice(4).split("-")
        if (limit)
            dateFieldHost.item.field.maximumDate = new Date(+limit[0], +limit[1] - 1, +limit[2])
        if (parts.includes("open"))
            dateFieldHost.item.field.openCalendar()
    }

    Loader {
        id: dateFieldHost
        active: false
        anchors.horizontalCenter: parent.horizontalCenter
        source: "components/DateFieldHost.qml"
    }
}
