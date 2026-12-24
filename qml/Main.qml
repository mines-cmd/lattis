pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Effects
import QtQuick.Layouts

ApplicationWindow {
    id: window

    readonly property Item frostSource: viewArea
    // A card can't sample what it is part of, so it sees only what is behind the page.
    readonly property Item frostBackdrop: backdropArea
    Binding { target: Frosting; property: "window"; value: window }
    Binding { target: Frosting; property: "source"; value: window.frostSource }
    Binding { target: Frosting; property: "backdrop"; value: window.frostBackdrop }
    // Blurred once for every card to take its slice of.
    Binding { target: Frosting; property: "blurred"; value: frostBlur.item as FrostBlur }
    property bool toolbarHovered: false
    property bool noticesHovered: false

    function launch(game) {
        if (game.installing ?? false) {
            if (!GameRunner.installing.includes(game.id))
                finishInstall(game)
            return
        }
        if (!game.installed && (game.platform === "proton" || game.platform === "linux")) {
            // A Flatpak app has no program to locate.
            if ((game.flatpak ?? "") === "")
                locateProgram(game)
            return
        }
        if (!game.installed && (game.launcher ?? "") === "")
            return
        // Without Legendary (a Flatpak Heroic) it stays what it was: open Heroic and copy the title.
        if (!game.installed && game.platform === "epic" && GameRunner.legendaryFound()) {
            if ((game.steamUpdate ?? "none") === "none")
                askEpicInstall(game)
            return
        }
        // Edits waiting for Steam to close: ask whether to restart it. With Steam closed,
        // they're written first without asking.
        if ((game.platform === "steam" || game.platform === "proton") && game.installed && game.pendingEdits === "steam"
                && !GameRunner.running.includes(game.id) && GameRunner.steamRunning()
                // GameRunner refuses the launch; asking to restart Steam first would be for nothing.
                && !Library.prefixBatch.running) {
            steamPrompt.active = true
            steamPrompt.item.ask(game)
            return
        }
        const error = GameRunner.launch(game.id)
        if (error !== "")
            showEmulatorMessage(game.installed ? qsTr("Couldn't launch %1").arg(game.title)
                                               : qsTr("Couldn't install %1").arg(game.title), error, game.id)
    }

    // Mod managers and programs run in a prefix are in `running` too, and aren't games.
    function runningGameKeys() {
        return GameRunner.running.filter(key => !key.startsWith("mod-manager:") && !key.startsWith("prefix-run:"))
    }

    function runningGameTitles() {
        return runningGameKeys().map(id => GameRunner.runningTitle(id))
    }

    property bool quitConfirmed: false

    function requestQuit() {
        const titles = runningGameTitles()
        const jobs = GameRunner.epicJobTitles()
        const uninstalls = GameRunner.uninstallTitles()
        if (titles.length === 0 && jobs.length === 0 && uninstalls.length === 0) {
            Qt.quit()
            return
        }
        quitPrompt.active = true
        quitPrompt.item.ask(titles, jobs, uninstalls)
    }

    onClosing: close => {
        if (quitConfirmed || (runningGameTitles().length === 0 && GameRunner.epicJobTitles().length === 0
                            && GameRunner.uninstallTitles().length === 0))
            return
        close.accepted = false
        requestQuit()
    }

    function openModManager(id) {
        const failure = qsTr("Couldn't launch %1").arg(GameRunner.runningTitle("mod-manager:" + id))
        const missing = GameRunner.missingPrefixGame(id)
        if (missing !== "") {
            toast.fail(failure, GameRunner.missingPrefixMessage(id), launchLink(missing))
            return
        }
        const error = GameRunner.launchModManager(id)
        showError(failure, error)
        if (error !== "")
            return
        const manager = Library.modManagers.find(m => m.id === id)
        if (manager?.leftover === "ask")
            toast.show(qsTr("%1 doesn't need its Steam shortcut now").arg(manager.name),
                       toastAction({ kind: "settings", category: "mod_managers", item: "" }))
    }

    // For a refusal that a first run of the game fixes.
    function launchLink(gameId): var {
        return { text: qsTr("Launch"), run: () => {
            const row = Library.rowOfGame(gameId)
            if (row >= 0) {
                launch(Library.gameAt(row))
                return
            }
            showError(qsTr("Couldn't launch %1").arg(Library.gameTitle(gameId)), GameRunner.launch(gameId))
        } }
    }

    // What the toast of a program running in a prefix says, by its session key.
    property var prefixRuns: ({})

    function runInPrefix(game) {
        if (!GameRunner.offersPrefixRun(game.id))
            return
        const plan = GameRunner.prefixRunPlan(game.id)
        if (plan.error !== undefined) {
            toast.fail(plan.title, plan.error, plan.launch !== "" ? launchLink(plan.launch) : null)
            return
        }
        if (plan.program !== "") {
            startInPrefix(game, plan.program)
            return
        }
        prefixPicker.game = game
        prefixPicker.setSource("settings/ProgramDialog.qml", {
            title: qsTr("Run a program in %1's prefix").arg(game.title),
            nameFilters: [qsTr("Windows programs (*.exe *.msi *.bat)"), qsTr("All files (*)")],
            currentFolder: plan.folder
        })
        prefixPicker.active = true
    }

    function startInPrefix(game, program) {
        const result = GameRunner.runInPrefix(game.id, program)
        if (result.error !== undefined) {
            toast.fail(result.title, result.error, result.launch !== "" ? launchLink(result.launch) : null)
            return
        }
        if (result.id === undefined)
            return
        prefixRuns[result.id] = qsTr("Running %1 in %2's prefix").arg(result.program).arg(game.title)
        toast.push({ id: result.id, kind: "loading", text: prefixRuns[result.id],
                     action: { text: qsTr("Force close"), run: () => GameRunner.forceClose(result.id) } })
    }

    Loader {
        id: prefixPicker
        property var game: ({})
        active: false
    }
    Connections {
        target: prefixPicker.item
        function onPicked(path) { window.startInPrefix(prefixPicker.game, path) }
        function onClosed() {
            prefixPicker.active = false
            browser.focusList()
        }
    }

    // The Needs you item's Copy report; the Troubleshooting card's own report is told in the Settings window.
    Connections {
        target: GameRunner
        function onReportMade(log, path, problem) {
            if (log === "")
                return
            if (problem !== "") {
                toast.fail(qsTr("Couldn't save the report"), problem)
                return
            }
            GameRunner.copyText(path)
            GameRunner.revealPath(path)
            toast.show(qsTr("Report saved, path copied"),
                       { text: qsTr("Open issue page"), run: () => GameRunner.openUrl(GameRunner.issueUrl) })
        }
    }

    function addModManager(gameId) {
        modManagerDialog.active = true
        modManagerDialog.item.openFor(null, [gameId])
    }

    Loader {
        id: modManagerDialog
        active: false
        source: "settings/ModManagerDialog.qml"
    }
    Connections {
        target: modManagerDialog.item
        function onSaved(name, gameId) {
            toast.show(qsTr("%1 added").arg(name), gameId === "" ? null
                       : { text: qsTr("Show"), run: () => browser.revealGame(gameId) })
        }
    }

    function askForceClose(game) {
        forceClosePrompt.active = true
        forceClosePrompt.item.ask(game)
    }

    function askEpicInstall(game, view) {
        epicInstall.active = true
        epicInstall.item.ask(game, view ?? "")
    }

    Loader {
        id: epicInstall
        active: false
        source: "views/EpicInstallDialog.qml"
    }
    Connections {
        target: epicInstall.item
        function onClosed() { browser.focusList() }
    }

    function askSteamUndo() {
        steamUndo.active = true
        steamUndo.item.open()
    }

    function openPlayHistory(game) {
        playHistory.active = true
        playHistory.item.openFor(game)
    }

    property bool steamSyncAsked: false
    function showSteamSyncResult() {
        if (SteamLibrary.message !== "")
            toast.fail(qsTr("Couldn't sync the Steam library"), SteamLibrary.message)
        else
            toast.show(SteamLibrary.statusLine !== "" ? SteamLibrary.statusLine : qsTr("Steam library synced"))
    }
    Connections {
        target: SteamLibrary
        function onChanged() {
            if (window.steamSyncAsked && !SteamLibrary.syncing) {
                window.steamSyncAsked = false
                window.showSteamSyncResult()
            }
        }
    }

    property bool statsOpen: false
    property bool overviewOpen: false
    // The notification center's popover is open: its bell (toolbar or rail) shows it.
    readonly property bool notificationsOpen: notificationsLoader.item?.visible ?? false
    // The views under the page stay drawn while it fades in and out.
    readonly property bool statsCovering: statsOpen && statsPage.opacity === 1
    readonly property bool overviewCovering: overviewOpen && overviewPage.opacity === 1
    readonly property string openPage: statsOpen ? "stats" : galleryOpen ? "gallery" : overviewOpen ? "overview" : ""

    // Switching between the pages keeps the old one drawn under the new one until the new one
    // covers it, so they crossfade instead of both fading through the game page.
    property string pageBelow: ""
    // Kept after the switch ends, so the old page fades out under the new one rather than over it.
    property string pageOnTop: ""

    function setStatsOpen(open, switching = false) {
        if (open === statsOpen)
            return
        if (open) {
            const below = openPage
            gamePageOpen = false
            setGalleryOpen(false, "", true)
            setOverviewOpen(false, true)
            pageBelow = below
            pageOnTop = "stats"
            statsPage.active = true
            statsOpen = true
            statsPage.item.start()
            if (statsPage.opacity === 1)
                pageBelow = ""
        } else {
            statsOpen = false
            pageBelow = ""
            if (!switching)
                statsPage.item.leave()
            browser.focusList()
        }
    }

    function setOverviewOpen(open, switching = false) {
        if (open === overviewOpen)
            return
        if (open) {
            const below = openPage
            gamePageOpen = false
            setStatsOpen(false, true)
            setGalleryOpen(false, "", true)
            pageBelow = below
            pageOnTop = "overview"
            overviewPage.asynchronous = false
            overviewPage.active = true
            overviewOpen = true
            overviewPage.item.start()
            if (overviewPage.opacity === 1)
                pageBelow = ""
        } else {
            overviewOpen = false
            pageBelow = ""
            if (!switching)
                overviewPage.item.leave()
            browser.focusList()
        }
    }

    property bool galleryOpen: false

    // Creating the page on the first click froze the window for ~20 ms before it showed.
    Timer {
        running: true
        interval: 2000
        onTriggered: {
            galleryPage.active = true
            galleryPage.item.warmUp()
            // Made over several frames, as it takes ~45 ms; a click before that finishes it at once.
            if (!overviewPage.active) {
                overviewPage.asynchronous = true
                overviewPage.active = true
            }
        }
    }
    readonly property bool galleryCovering: galleryOpen && galleryPage.opacity === 1
    readonly property bool pageCovering: statsCovering || galleryCovering || overviewCovering
    // A page showing the backdrop behind it, also while it fades out.
    readonly property bool pageBackdrop: Theme.backdrop.pages
        && (openPage !== "" || statsPage.visible || galleryPage.visible || overviewPage.visible)
    // A view shown only while Library.temporaryView lasts, so the saved one comes back with it.
    property string viewOverride: ""
    readonly property bool gridView: (viewOverride !== "" ? viewOverride : General.view) === "grid"

    Connections {
        target: Library
        function onTemporaryViewEnded(restored) {
            if (window.viewOverride === "")
                return
            if (restored)
                window.changeView(General.view, true)
            else
                window.changeView(window.viewOverride, false)
        }
        function onTemporaryViewEndRequested() {
            window.changeView(General.view, true, () => Library.finishTemporaryView())
        }
    }
    // Ending it then switches back: the games must change under the switch's snapshot, not before it.
    Binding { target: Library; property: "deferTemporaryEnd"; value: window.viewOverride !== "" }
    // Here rather than in GameGrid: a Binding destroyed with its Loader item doesn't restore the value.
    Binding { target: Library; property: "gridView"; value: window.gridView }
    readonly property Item browser: gridLoader.item ?? gameList
    readonly property string browserSelectedId: browser.selectedId
    onBrowserSelectedIdChanged: WindowState.setSelectedGame(browserSelectedId)
    readonly property Item details: gridView ? pageDetails.item : listDetails.item
    property bool gamePageOpen: false
    // 0 shows the grid, 1 the game page. They take turns over the shared backdrop rather than
    // crossfading, which shows both layouts at once: two titles, two Launch buttons.
    property real gamePageShown: gamePageOpen ? 1 : 0
    Behavior on gamePageShown {
        enabled: Motion.fades
        MotionNumber { fade: true; speed: "normal"; linear: true }
    }
    readonly property bool gamePageCovering: gamePageOpen && gamePageShown === 1

    // From the switch until the snapshot starts to fade: the new view's art loads without fading in,
    // to show whole when the snapshot goes.
    property bool viewCovered: false
    // The new view rises into place from this far down as the snapshot fades.
    property real viewRise: 0
    // The views' own opacity, 0 between the old view going and the new one coming.
    property real viewShown: 1
    // A page closing onto a new view goes quicker, as the view waits for it to be gone.
    property bool pageFastOut: false

    // Kept as the grid changes it: by the time gridView turns false the grid may already be gone.
    property var gridSelection: ({ id: "", ids: [] })

    onGridViewChanged: {
        if (!gridView) {
            gamePageOpen = false
            pageDetails.active = false
            if (gridSelection.id !== "") {
                gameList.selectGame(gridSelection.id)
                gameList.setSelection(gridSelection.ids)
            }
        }
        Qt.callLater(() => browser.focusList())
    }

    function setGamePageOpen(open) {
        if (open === gamePageOpen)
            return
        if (open) {
            if (!gridView || browser.currentGame.id === undefined)
                return
            setStatsOpen(false, true)
            setGalleryOpen(false, "", true)
            setOverviewOpen(false, true)
            pageDetails.active = true
            gamePageOpen = true
            gamePage.forceActiveFocus()
        } else {
            gamePageOpen = false
            browser.focusList()
        }
    }

    function switchView() {
        changeView(gridView ? "list" : "grid", false)
    }

    // `temporary` shows the view without saving it, until the temporary view ends.
    // `then` runs with the switch, after the view changes.
    function changeView(next: string, temporary: bool, then = null) {
        // One reset for the view's grouping and whatever `then` changes, not one each (~100 ms apiece).
        // Not without `then`: a grid made while held would be made again by the reset after it.
        const apply = () => {
            if (!then) {
                applyView()
                return
            }
            Library.holdRebuilds()
            try {
                applyView()
            } finally {
                Library.releaseRebuilds()
            }
        }
        const applyView = () => {
            if (temporary) {
                viewOverride = next === General.view ? "" : next
            } else {
                viewOverride = ""
                showError(qsTr("Couldn't save the setting"), General.setView(next))
            }
            if (then)
                then()
        }
        if ((next === "grid") === gridView) {
            apply()
            return
        }
        // The pages sit over the views: switching under one would show nothing, so it closes to reveal the new view.
        if (openPage !== "") {
            const closePages = () => {
                setStatsOpen(false)
                setOverviewOpen(false)
                setGalleryOpen(false)
            }
            // Closed at once, the page began to fade in the frame that made the grid (~170 ms), so the
            // fade showed up nearly half done. The page waits, still, until the new view is made and drawn.
            viewCovered = Motion.fades
            // The page shows the backdrop through it, so the new view, drawn under it for its last frames
            // to load the covers, showed through for a frame before it hid to fade in. Just above Qt's
            // 0.001 cut-off it is still drawn, and can't be seen.
            if (Motion.fades)
                viewShown = 0.002
            apply()
            if (!Motion.fades) {
                closePages()
                return
            }
            closePageWhen(() => newViewReady(), () => {
                pageFastOut = true
                viewCovered = false
                viewShown = 0
                viewRise = Motion.on ? Theme.motion.viewSwitchRise : 0
                closePages()
                pageReveal.restart()
            })
            return
        }
        if (!Motion.fades || setupGuide.active || gamePageCovering) {
            apply()
            return
        }
        if (viewWait.running)
            revealView()
        viewReveal.complete()
        pageReveal.complete()
        viewCover.pending = apply
        // Not just the library: the backdrop changes with the view too.
        viewArea.grabToImage(result => {
            // The url is only good while the result lives.
            viewCover.grab = result
            viewSnapshot.source = result.url
            // Setting the source can load the image and run onStatusChanged's coverView() already.
            if (viewCover.pending !== null && viewSnapshot.status === Image.Ready)
                coverView()
        })
    }

    // Only once the snapshot can be drawn: switching before it is would show the new view half-made.
    function coverView() {
        const apply = viewCover.pending
        viewCover.pending = null
        viewCover.opacity = 1
        viewCovered = true
        viewShown = 0
        apply()
        viewRise = Motion.on ? Theme.motion.viewSwitchRise : 0
        viewWait.since = Date.now()
        viewWait.start()
    }

    function newViewReady(): bool {
        return gridView ? (gridLoader.item?.artReady() ?? true) : !(listDetails.item?.heroLoading ?? false)
    }

    function revealView() {
        viewWait.stop()
        viewCovered = false
        viewReveal.restart()
    }

    // The page stays until the game's art is in: fading off at once showed the art pop in and the
    // hero's own switch play through the page.
    function closePageOnGame(id, close) {
        browser.revealGame(id)
        if (!Motion.fades) {
            close()
            return
        }
        closePageWhen(() => gameShown(id), close)
    }

    function closePageWhen(ready, close) {
        pageWait.stop()
        pageWait.settle = 0
        viewsUnderPage = false
        pageWait.ready = ready
        pageWait.close = close
        pageWait.since = Date.now()
        pageWait.start()
    }

    function gameShown(id): bool {
        if (gridView)
            return gridLoader.item?.artReady() ?? true
        return !listDetails.item || (listDetails.item.shownHeroGame.id === id && !listDetails.item.heroLoading)
    }

    function setGalleryOpen(open, gameId = "", switching = false) {
        if (open === galleryOpen)
            return
        if (open) {
            const below = openPage
            gamePageOpen = false
            setStatsOpen(false, true)
            setOverviewOpen(false, true)
            pageBelow = below
            pageOnTop = "gallery"
            galleryPage.active = true
            galleryOpen = true
            galleryPage.item.start(gameId)
            if (galleryPage.opacity === 1)
                pageBelow = ""
        } else {
            galleryOpen = false
            pageBelow = ""
            if (!switching)
                galleryPage.item.leave()
            browser.focusList()
        }
    }

    Loader {
        id: steamPrompt
        active: false
        source: "views/SteamLaunchPrompt.qml"
    }
    Connections {
        target: steamPrompt.item
        function onFailed(title, error) { window.showEmulatorMessage(title, error, steamPrompt.item.game.id) }
        function onClosed() { browser.focusList() }
    }

    // An Undo handed over from a closed Settings window or editor still has somewhere to say why not.
    Connections {
        target: SettingUndo
        function onFailed(title, error) {
            if (!(window.settingsWindow?.visible ?? false))
                toast.fail(title, error)
        }
    }
    Connections {
        target: Library
        function onUndoOffered(token, text, failure) {
            if (!(window.settingsWindow?.changing ?? false))
                toast.showUndo(text, token, failure)
        }
    }

    Loader {
        id: forceClosePrompt
        active: false
        source: "views/ForceClosePrompt.qml"
    }
    Connections {
        target: forceClosePrompt.item
        function onFailed(title, error) { toast.fail(title, error) }
        function onClosed() { browser.focusList() }
    }

    Loader {
        id: steamUndo
        active: false
        source: "views/WaitingUndoPrompt.qml"
    }
    Connections {
        target: steamUndo.item
        function onFailed(title, error) { toast.fail(title, error) }
        function onClosed() { browser.focusList() }
    }

    Loader {
        id: playHistory
        active: false
        source: "views/PlayHistoryPopup.qml"
    }
    Connections {
        target: playHistory.item
        function onFailed(title, error) { toast.fail(title, error) }
        function onUndoOffered(text, link, duration) { toast.show(text, link, duration) }
        function onClosed() { browser.focusList() }
    }

    Loader {
        id: locatePicker
        property var game: ({})
        active: false
    }
    Connections {
        target: locatePicker.item
        function onPicked(file) {
            window.showError(qsTr("Couldn't set the program"), Library.locateProgram(locatePicker.game.id, file))
        }
        function onClosed() { locatePicker.active = false }
    }
    // The dialog opens as it's made, so its title and filters go in with it.
    function locateProgram(game) {
        locatePicker.game = game
        locatePicker.setSource("views/RomFileDialog.qml", {
            title: qsTr("Locate the program of %1").arg(game.title ?? ""),
            nameFilters: game.platform === "linux"
                         ? [qsTr("Linux programs (*.sh *.x86_64 *.x86 *.AppImage *.appimage *.bin)"), qsTr("All files (*)")]
                         : [qsTr("Windows programs (*.exe)"), qsTr("All files (*)")]
        })
        locatePicker.active = true
    }

    // A launch's error, with the way to what fixes it where there is one.
    function showEmulatorMessage(title, text, gameId) {
        if (text === GameRunner.prefixUnavailable(gameId)) {
            toast.fail(title, text, { text: qsTr("Properties"), run: () => editGame(gameId, 2) })
            return
        }
        // A launch refused for a bulk move has nothing to do with the emulator.
        const emulator = Library.prefixBatch.running ? "" : GameRunner.missingEmulator(gameId)
        toast.fail(title, text, emulator === "" ? null
                   : { text: qsTr("Emulators"), run: () => openSettingsAt("emulators", emulator) })
    }

    // [launch] while_running = "minimize": out of the way while a game runs, back when the
    // last one exits.
    property bool minimizedForGame: false

    // Set by main.cpp once the first frame is shown.
    property bool startedUp: false

    onStartedUpChanged: {
        if (!startedUp)
            return
        if (General.missingLibrary !== "") {
            missingLibraryPrompt.active = true
            missingLibraryPrompt.item.ask(General.missingLibrary, General.missingLibraryStaged)
        } else {
            afterStartUp()
        }
    }

    function afterStartUp() {
        if (Library.setupPending)
            openSetup()
        else if (AppUpdate.whatsNewVersion !== "")
            showWhatsNew()
    }

    // The marker goes at once so the note shows once; the notes stay in the link.
    function showWhatsNew() {
        const version = AppUpdate.whatsNewVersion
        const notes = AppUpdate.whatsNewNotes
        AppUpdate.dismissWhatsNew()
        updatedVersion = version
        updatedNotes = notes
        Notifications.addRecent({ kind: "updated", icon: "chip", title: qsTr("Updated Lattis to %1").arg(version),
                                  detail: qsTr("Restarted"), notesRef: notes.trim() !== "" ? "Lattis|" + version : "",
                                  notes: notes })
        toast.show(qsTr("Updated to %1").arg(version), {
            text: qsTr("What's new"),
            run: () => openWhatsNew()
        }, 10000)
    }

    property string updatedVersion: ""
    property string updatedNotes: ""

    function openWhatsNew() {
        whatsNewDialog.active = true
        whatsNewDialog.item.heading = ""
        whatsNewDialog.item.sections = []
        whatsNewDialog.item.version = updatedVersion
        whatsNewDialog.item.notes = updatedNotes
        whatsNewDialog.item.open()
    }

    // Emulators and games updated since the toast last went away; one update at a time or "Update all".
    property var emulatorReleases: []

    // `id` is the install job's key: an emulator's id, or "game:<id>" (mod managers included).
    function emulatorUpdated(name, version, notes, id) {
        // The update is already gone from Installer.updates when this is emitted, so the icon comes from the
        // thing updated; the entry keeps what it needs for good.
        const update = Installer.updates.find(u => u.name === name && u.version === version)
        const gameId = id.startsWith("game:") ? id.slice(5) : ""
        const image = update ? UpdateInfo.icon(update)
                    : gameId === "" ? Library.emulatorIcon(id)
                    : UpdateInfo.icon({ kind: gameId.startsWith("mod-manager:") ? "manager" : "game", gameId })
        Notifications.addRecent({ kind: "updated", icon: "chip", image: image,
                                  title: qsTr("Updated %1 to %2").arg(name).arg(version), strong: name,
                                  notesRef: notes.trim() !== "" ? name + "|" + version : "", notes: notes,
                                  notesUrl: update?.url ?? "" })
        // The open updates dialog shows the notes and the result itself.
        if (updatesDialog.item?.opened)
            return
        emulatorReleases = emulatorReleases.concat([{ name, version, notes }])
        const count = emulatorReleases.length
        toast.push({
            // One toast for them all: its link opens every update's notes.
            id: "updated",
            text: count === 1 ? qsTr("Updated %1 to %2").arg(name).arg(version)
                              : qsTr("Updated %n item(s)", "", count),
            action: { text: qsTr("What's new"), run: () => openEmulatorNotes() },
            duration: Math.max(Theme.toast.duration, 10000)
        })
    }

    function openEmulatorNotes() {
        const releases = emulatorReleases
        emulatorReleases = []
        if (releases.length === 0)
            return
        whatsNewDialog.active = true
        whatsNewDialog.item.heading = releases.length === 1
            ? qsTr("What's new in %1 %2").arg(releases[0].name).arg(releases[0].version)
            : qsTr("What's new in your updates")
        whatsNewDialog.item.notes = releases.length === 1 ? releases[0].notes : ""
        whatsNewDialog.item.sections = releases.length === 1 ? []
            : releases.map(r => ({ title: r.name + " " + r.version, notes: r.notes }))
        whatsNewDialog.item.open()
    }

    property bool updateCheckAsked: false
    property bool itemCheckPending: false
    property bool appCheckPending: false
    property bool appChecked: false
    property int itemsChecked: 0
    property int itemsFailed: 0

    function checkForUpdates() {
        if (updateCheckAsked)
            return
        itemsChecked = 0
        itemsFailed = 0
        itemCheckPending = Installer.checkUpdatesAsked() > 0
        appChecked = AppUpdate.available && General.checkForUpdates
        if (appChecked)
            AppUpdate.check()
        appCheckPending = appChecked && AppUpdate.state === "checking"
        if (!itemCheckPending && !appChecked) {
            toast.show(qsTr("Nothing installed by Lattis to check"))
            return
        }
        updateCheckAsked = true
        if (itemCheckPending || appCheckPending)
            toast.push({ id: "update-check", kind: "loading", text: qsTr("Checking for updates…") })
        reportUpdateCheck()
    }

    function reportUpdateCheck() {
        if (!updateCheckAsked || itemCheckPending || appCheckPending)
            return
        updateCheckAsked = false
        const updates = Installer.updates
        const appNew = appChecked && AppUpdate.hasUpdate
        const checked = itemsChecked + (appChecked ? 1 : 0)
        const failed = itemsFailed + (appChecked && AppUpdate.state === "failed" ? 1 : 0)
        const appText = appNew ? qsTr("Update available for %1: %2").arg("Lattis").arg(AppUpdate.latestVersion) : ""
        const appReview = { text: qsTr("Review"), run: () => window.run("update_app") }
        const failure = failed === 0 ? ""
            : failed === checked ? qsTr("Couldn't reach the releases")
            : qsTr("couldn't check %n item(s)", "", failed)
        const failedCheck = updates.length === 0 && !appNew && failed > 0
        const text = updates.length === 0
            ? (appNew ? appText : failed === checked ? failure : failed > 0 ? qsTr("No updates found; %1").arg(failure) : qsTr("Everything is up to date"))
            : updates.length === 1 ? qsTr("Update available for %1: %2").arg(updates[0].name).arg(updates[0].version)
            : qsTr("%n update(s) available", "", updates.length)
        toast.push({
            id: "update-check",
            kind: failedCheck ? "error" : "success",
            text: failedCheck ? qsTr("Couldn't check for updates") : text,
            details: failedCheck ? text : "",
            action: updates.length > 0 ? { text: qsTr("Review"), run: () => window.run("update_emulators") }
                  : appNew ? appReview : null
        })
        if (appNew && updates.length > 0)
            toast.push({ id: "update-check-app", kind: "success", text: appText, action: appReview })
    }

    Connections {
        target: AppUpdate
        enabled: window.appCheckPending
        function onChanged() {
            if (AppUpdate.state === "checking")
                return
            window.appCheckPending = false
            window.reportUpdateCheck()
        }
    }
    Connections {
        target: Installer
        function onEmulatorUpdated(name, version, notes, id) { window.emulatorUpdated(name, version, notes, id) }
        // Only ever an old version that couldn't go to the trash.
        function onMessage(text) { toast.fail(qsTr("Couldn't remove an old version"), text) }
        function onReviewRequested(gameId) { window.openUpdates(gameId) }
        function onUpdatesChecked(checked, failed) {
            if (!window.itemCheckPending)
                return
            window.itemCheckPending = false
            window.itemsChecked = checked
            window.itemsFailed = failed
            window.reportUpdateCheck()
        }
    }

    function openUpdates(gameId) {
        updatesDialog.active = true
        updatesDialog.item.show(gameId)
    }

    function showSkippedUpdates() {
        updatesDialog.item?.setShowSkipped(true)
    }

    function openUpdate() {
        updateDialog.active = true
        updateDialog.item.open()
    }

    function openSetup(step) {
        setupGuide.reopened = !Library.setupPending
        setupGuide.active = true
        setupGuide.item.goTo(step ?? 0)
        setupGuide.item.forceActiveFocus()
        setupFocus.restart()
    }

    // The app menu hands focus back to what it took it from once its exit animation ends, after the guide has asked for it.
    Timer {
        id: setupFocus
        interval: 400
        onTriggered: setupGuide.item?.forceActiveFocus()
    }

    Connections {
        target: GameRunner
        function onMessage(text, title, action) {
            const link = window.toastAction(action)
            if (title !== "")
                toast.fail(title, text, link)
            else
                toast.show(text, link)
        }
        function onSessionStarted(id) {
            if (id.startsWith("mod-manager:"))
                return
            if (GameRunner.minimizeWhileRunning &&window.visibility !== Window.Minimized) {
                window.minimizedForGame = true
                window.showMinimized()
            }
        }
        function onSessionEnded() {
            if (window.minimizedForGame && window.runningGameKeys().length === 0) {
                window.minimizedForGame = false
                window.showNormal()
            }
        }
        function onStartingChanged() {
            window.showStartingManagers()
            for (const key in window.prefixRuns) {
                toast.update(key, { text: GameRunner.starting.includes(key)
                    ? qsTr("Starting: umu is downloading Proton and its runtime (first run only, can take minutes)…")
                    : window.prefixRuns[key] })
            }
        }
        function onProgramEnded(key, text, details, kind, action) {
            delete window.prefixRuns[key]
            if (text === "")
                toast.dismissLoading(key)
            else
                toast.push({ id: key, text: text, details: details, kind: kind, action: window.toastAction(action) })
        }
    }

    // A manager has no page to say that umu is still downloading, so a toast does.
    property var startingManagers: []
    function showStartingManagers() {
        const now = GameRunner.starting.filter(key => key.startsWith("mod-manager:"))
        for (const key of now) {
            if (!startingManagers.includes(key))
                toast.push({ id: key, kind: "loading", text: qsTr("Starting %1: umu is downloading Proton and its runtime (first run only)…")
                                                                 .arg(GameRunner.runningTitle(key)) })
        }
        for (const key of startingManagers) {
            if (!now.includes(key))
                toast.dismissLoading(key)
        }
        startingManagers = now
    }

    // A lookup of new games is one loading toast, which its result takes over. The setup guide's
    // Done step shows it itself.
    readonly property bool lookupShown: ScanLookup.running && !(setupGuide.active && !setupGuide.reopened)
    readonly property string lookupProgress: qsTr("Looking up new games: %1 of %2").arg(ScanLookup.progressDone)
                                                                                    .arg(ScanLookup.progressTotal)
    property bool lookupFailed: false

    onLookupShownChanged: {
        if (lookupShown)
            toast.push({ id: "scan", kind: "loading", text: lookupProgress })
        else
            // Later: the result, if there is one, comes right after the lookup stops running.
            Qt.callLater(window.endLookupToast)
    }
    onLookupProgressChanged: if (lookupShown) toast.update("scan", { text: lookupProgress })

    function endLookupToast() {
        if (!lookupShown)
            toast.dismissLoading("scan")
    }

    Connections {
        target: ScanLookup
        function onFinished(written, unresolved, failed) { window.lookupFailed = written === 0 && failed > 0 }
        function onMessage(text, review) {
            // The setup guide's Done step says it already (on the first start: reopened, it has no summary).
            if (setupGuide.active && !setupGuide.reopened)
                return
            toast.push({
                // With more games waiting, the loading toast stays and this one stacks beside it.
                id: ScanLookup.running ? "" : "scan",
                text: window.lookupFailed ? qsTr("Couldn't look up new games") : text,
                details: window.lookupFailed ? text : "",
                kind: window.lookupFailed ? "error" : "success",
                action: review ? { text: qsTr("Review"), run: () => window.openBulkLookup() } : null
            })
        }
    }

    // The Export all backups job (the Library overview's Save backups card): one toast with a fixed id that shows
    // its progress, then what came of it. The dialog closed when it started.
    Connections {
        target: Backups
        function onProgressChanged() {
            if (!Backups.running)
                return
            const percent = Backups.total > 0 ? Math.min(99, Math.floor(100 * Backups.bytes / Backups.total)) : 0
            if (Backups.kind === "save-backups")
                toast.push({ id: "save-backups-export", kind: "loading", text: qsTr("Exporting save backups · %1%").arg(percent) })
            // A scheduled one has no dialog to show it; one made from a dialog shows its own progress there.
            else if (Backups.scheduledRun)
                toast.push({ id: "scheduled-backup-" + Backups.kind, kind: "loading",
                             text: (Backups.kind === "library" ? qsTr("Backing up the library · %1%") : qsTr("Backing up saves · %1%")).arg(percent) })
        }
        function onFinished(kind, path, error, scheduled) {
            if (scheduled) {
                const id = "scheduled-backup-" + kind
                const library = kind === "library"
                if (error === "") {
                    const folder = path.slice(0, path.lastIndexOf("/"))
                    toast.push({
                        id: id,
                        kind: "success",
                        text: library ? qsTr("Library backed up") : qsTr("Saves backed up"),
                        action: { text: qsTr("Show"), run: () => {
                            const failure = GameRunner.openPath(folder)
                            if (failure !== "")
                                toast.fail(qsTr("Couldn't open the folder"), failure)
                        } }
                    })
                } else {
                    // The Needs you list already holds a failure, with its reason.
                    toast.dismissLoading(id)
                }
                return
            }
            if (kind !== "save-backups")
                return
            if (error === "") {
                const folder = path.slice(0, path.lastIndexOf("/"))
                toast.push({
                    id: "save-backups-export",
                    kind: "success",
                    text: qsTr("Exported %n backup(s) to %1", "", Backups.exportCount).arg(Backups.target(path).place),
                    action: { text: qsTr("Show"), run: () => {
                        const failure = GameRunner.openPath(folder)
                        if (failure !== "")
                            toast.fail(qsTr("Couldn't open the folder"), failure)
                    } }
                })
            } else if (error === qsTr("Cancelled")) {
                toast.dismissLoading("save-backups-export")
            } else {
                toast.dismiss("save-backups-export")
                toast.fail(qsTr("Couldn't export save backups"), error)
            }
        }
    }

    // A toast's action from the description a C++ `message` gives: `kind` and what it needs.
    function toastAction(action): var {
        const open = (title, error) => { if (error !== "") toast.fail(title, error) }
        switch (action?.kind) {
        case "openPath":
            return { text: qsTr("Open folder"), run: () => open(qsTr("Couldn't open the folder"), GameRunner.openPath(action.path)) }
        case "openLog":
            return { text: qsTr("Open log"), run: () => open(qsTr("Couldn't open the log"), GameRunner.openPath(action.path)) }
        case "play":
            return { text: qsTr("Play"), run: () => {
                const game = Library.gameWithId(action.gameId)
                if (game.id !== undefined)
                    window.launch(game)
            } }
        case "editGame":
            return { text: qsTr("Properties"), run: () => window.editGame(action.gameId, action.tab) }
        case "openHeroic":
            return { text: qsTr("Open Heroic"), run: () => open(qsTr("Couldn't open Heroic"), GameRunner.openHeroic()) }
        case "settings":
            return { text: qsTr("Settings"), run: () => window.openSettingsAt(action.category, action.item) }
        }
        return null
    }

    function editGame(id, tab) {
        editorLoader.active = true
        editorLoader.item.openFor(id, tab)
    }

    function addGame() {
        const apps = Library.installedApps()
        if (apps.length === 0) {
            romPicker.active = true
            return
        }
        addDialog.active = true
        addDialog.item.openWith(apps)
    }
    function addGameFile(file) {
        editorLoader.active = true
        editorLoader.item.openForFile(file)
    }

    Loader {
        id: addDialog
        active: false
        source: "views/AddGameDialog.qml"
    }
    Connections {
        target: addDialog.item
        function onAppPicked(app) {
            if (app.existing !== "") {
                browser.selectGame(app.existing)
                return
            }
            editorLoader.active = true
            editorLoader.item.openForApp(app)
        }
        function onFileRequested() { romPicker.active = true }
        function onClosed() {
            addDialog.active = false
            browser.focusList()
        }
    }

    Loader {
        id: editorLoader
        active: false
        source: "views/GameEditor.qml"
    }
    Connections {
        target: editorLoader.item
        function onClosed() { browser.focusList() }
        function onSaved(id) { browser.selectGame(id) }
        function onSelectRequested(id) { browser.selectGame(id) }
        function onRemoved(next) { browser.selectGame(next) }
        function onMessage(text) { toast.show(text) }
        function onActionMessage(text, action) { toast.show(text, window.toastAction(action)) }
        function onUndoOffered(text, link) { toast.show(text, link) }
        function onFailed(title, error) { toast.fail(title, error) }
        function onAddModManagerRequested(gameId) { addModManager(gameId) }
        function onDlcUnsure(file, fileName) {
            dlcPrompt.active = true
            dlcPrompt.item.ask(file, fileName)
        }
        function onInstallerAsked(file, fileName) {
            installerPrompt.active = true
            installerPrompt.item.ask(file, fileName)
        }
        function onInstallerRequested(file) { window.installFrom(file) }
        function onShortcutFound(text) {
            toast.show(text, { text: qsTr("Add existing shortcuts"),
                               run: () => openSettingsAt("steam", "shortcuts") })
        }
    }

    Loader {
        id: dlcPrompt
        active: false
        source: "views/DlcPrompt.qml"
    }
    Connections {
        target: dlcPrompt.item
        function onConfirmed(file) { editorLoader.item.openForFile(file, true) }
        function onClosed() { browser.focusList() }
    }

    // Files put off with Not now aren't asked about again until the next start.
    property var postponedUnsure: []
    function askUnsureRoms() {
        const files = Library.unsureRoms.filter(f => !postponedUnsure.includes(f.id))
        if (files.length === 0 || setupGuide.active || (unsureDialog.item?.opened ?? false))
            return
        unsureDialog.active = true
        unsureDialog.item.ask(files)
    }
    Loader {
        id: unsureDialog
        active: false
        source: "views/UnsureDlcDialog.qml"
    }
    Connections {
        target: unsureDialog.item
        function onPostponed(ids) { window.postponedUnsure = window.postponedUnsure.concat(ids) }
        function onFailed(title, error) { toast.fail(title, error) }
        function onClosed() { browser.focusList() }
    }
    Connections {
        target: Library
        function onUnsureRomsChanged() { Qt.callLater(window.askUnsureRoms) }
    }

    Loader {
        id: romPicker
        active: false
        source: "views/RomFileDialog.qml"
    }
    Connections {
        target: romPicker.item
        function onPicked(file) { window.addGameFile(file) }
        function onClosed() { romPicker.active = false }
    }

    property var settingsWindow: null
    property var bulkLookupWindow: null

    function openBulkLookup(from, forTags) {
        if (bulkLookupWindow === null)
            bulkLookupWindow = createWindow("views/BulkLookup.qml")
        bulkLookupWindow.returnTo = from ?? window
        if (forTags)
            bulkLookupWindow.suggestTagsForEveryGame()
        else
            bulkLookupWindow.show()
    }

    // Created on first use, not at startup, to keep the main window's first frame fast.
    function openSettings() {
        if (settingsWindow === null) {
            settingsWindow = createWindow("settings/SettingsWindow.qml")
            settingsWindow.game = Qt.binding(() => browser.currentGame)
            settingsWindow.lookUpMissing.connect(() => openBulkLookup(settingsWindow))
            settingsWindow.suggestTagsFromIgdb.connect(() => openBulkLookup(settingsWindow, true))
            settingsWindow.openUpdate.connect(() => {
                raise()
                requestActivate()
                openUpdate()
            })
            settingsWindow.runSetupGuide.connect(() => {
                settingsWindow.visible = false
                raise()
                requestActivate()
                openSetup()
            })
        }
        settingsWindow.visible = true
        settingsWindow.raise()
        settingsWindow.requestActivate()
    }

    function openSettingsAt(category, item) {
        openSettings()
        settingsWindow.showCategory(category, item)
    }

    property int windowedVisibility: General.startedFullscreen
        ? (WindowState.maximized("main") ? Window.Maximized : Window.Windowed)
        : Window.Windowed

    function toggleFullscreen() {
        if (visibility === Window.FullScreen) {
            visibility = windowedVisibility
        } else {
            windowedVisibility = visibility
            visibility = Window.FullScreen
        }
    }

    function run(name) {
        // The game they'd act on is the one selected in the list under the page, which nothing on screen shows.
        if (pageCovering && Actions.inGroup(name, "game"))
            return
        // The viewer's own handler toggles the open item's favorite instead.
        if (name === "toggle_favorite" && ((details?.viewerOpen ?? false) || (galleryPage.item?.viewerOpen ?? false)))
            return
        if (name.startsWith("show_platform_")) {
            const platform = Library.platforms[parseInt(name.slice("show_platform_".length)) - 1]
            if (platform !== undefined)
                Library.showPlatform(platform.id)
            return
        }
        switch (name) {
        case "show_all":
            Library.showPlatform("")
            break
        case "next_view":
        case "previous_view": {
            const views = [""].concat(Library.platforms.map(p => p.id))
            const step = name === "next_view" ? 1 : -1
            const i = views.indexOf(Library.onlyPlatform)
            Library.showPlatform(views[(i + step + views.length) % views.length])
            break
        }
        case "toggle_favorite":
        case "hide_game":
            if (browser.selectionCount > 0) {
                runOnMany(name, browser.selectedIds())
                break
            }
            runOn(name, browser.currentGame)
            break
        case "launch":
        case "open_platform":
        case "open_folder":
        case "open_save_folder":
        case "run_in_prefix":
        case "open_mod_manager":
        case "game_settings":
        case "play_history":
        case "steam_properties":
        case "remove_game":
        case "uninstall_game":
            runOn(name, browser.currentGame)
            break
        case "game_menu":
            if (browser.currentGame.id !== undefined)
                browser.openMenu(Library.rowOfGame(browser.currentGame.id))
            break
        case "app_menu": rail.openMenu(); break
        case "notifications": toggleNotifications(false); break
        case "undo": toast.undo(); break
        case "overview": setOverviewOpen(!overviewOpen); break
        case "play_statistics": setStatsOpen(!statsOpen); break
        case "gallery": setGalleryOpen(!galleryOpen); break
        case "add_game": addGame(); break
        case "toggle_fullscreen": toggleFullscreen(); break
        case "toggle_rail":
            showError(qsTr("Couldn't save the setting"), General.setRailHidden(!General.railHidden))
            break
        case "toggle_view": switchView(); break
        case "open_game_page": setGamePageOpen(true); break
        case "toggle_grid_panel":
            if (gridView)
                showError(qsTr("Couldn't save the setting"), General.setGridPanel(!General.gridPanel))
            break
        case "toggle_toolbar":
            showError(qsTr("Couldn't save the setting"), General.setToolbar(!General.toolbar))
            break
        case "open_settings": openSettings(); break
        case "setup_guide": openSetup(); break
        case "look_up_missing": openBulkLookup(); break
        case "scan_roms":
            if (!Library.scanning)
                Library.scanNow()
            break
        case "sync_steam":
            if (SteamLibrary.configured && !SteamLibrary.syncing) {
                SteamLibrary.syncNow()
                steamSyncAsked = SteamLibrary.syncing
                if (steamSyncAsked)
                    toast.show(qsTr("Syncing Steam library…"))
                else
                    showSteamSyncResult()
            }
            break
        case "apply_steam_changes":
            if (Library.steamWaiting.length > 0 && !GameRunner.closingSteam)
                showError(qsTr("Couldn't apply the Steam changes"), GameRunner.closeSteamAndApply())
            break
        case "apply_heroic_changes":
            if (Library.heroicWaiting.length > 0 && !GameRunner.closingHeroic)
                showError(qsTr("Couldn't apply the Heroic changes"), GameRunner.closeHeroicAndApply())
            break
        case "about":
            aboutDialog.active = true
            aboutDialog.item.open()
            break
        case "update_app": openUpdate(); break
        case "check_updates": checkForUpdates(); break
        case "update_emulators":
            openUpdates()
            break
        case "whats_new": openWhatsNew(); break
        case "open_data_folder":
            showError(qsTr("Couldn't open the data folder"), GameRunner.openDataFolder())
            break
        case "back_up_library": openSettingsAt("library", "backup-library"); break
        case "back_up_saves": openSettingsAt("library", "backup-saves"); break
        case "import_backup": openSettingsAt("library", "import"); break
        case "show_shortcuts": openSettingsAt("keyboard"); break
        case "quit": requestQuit(); break
        case "delete_backup": overviewPage.item?.deleteBackup(); break
        default:
            // The list is under a covering page: its keys would move the selection and take focus from the page.
            if (!(pageCovering && (browser.coveredActions ?? []).includes(name)))
                browser.run(name)
        }
    }

    // The button logic lives in GameDetails, which grid view doesn't create until it needs it.
    function activateOn(button, game) {
        if (details === null)
            pageDetails.active = true
        details.activate(button, game)
    }

    function runOn(name, game) {
        if (game.id === undefined)
            return
        switch (name) {
        case "launch": launch(game); break
        case "update_game":
            if (game.launcher === "heroic")
                GameRunner.update(game.id)
            else
                Installer.review(game.id)
            break
        case "toggle_favorite": activateOn("favorite", game); break
        case "open_platform": activateOn("open_platform", game); break
        case "open_folder": activateOn("folder", game); break
        case "open_save_folder": activateOn("save_folder", game); break
        case "run_in_prefix": runInPrefix(game); break
        case "open_mod_manager": activateOn("mod_manager", game); break
        case "open_game_page": setGamePageOpen(true); break
        case "add_mod_manager": addModManager(game.id); break
        case "game_settings": editGame(game.id); break
        case "hide_game": hideGame(game); break
        case "play_history": openPlayHistory(game); break
        case "steam_properties":
            showError(qsTr("Couldn't open Steam"), GameRunner.openSteamProperties(game.id))
            break
        case "verify_files":
            showError(qsTr("Couldn't verify %1").arg(game.title), GameRunner.verifyEpic(game.id))
            break
        case "uninstall_game": uninstallGame(game); break
        case "remove_game": removeGame(game); break
        }
    }

    function runOnMany(name, ids) {
        const games = ids.map(id => Library.gameAt(Library.rowOfGame(id)))
        switch (name) {
        case "toggle_favorite":
            showError(qsTr("Couldn't update favorites"),
                      Library.setGamesValue(ids, "favorite", !games.every(g => g.favorite)))
            break
        case "hide_game": {
            const hide = games.some(g => !g.hidden)
            const next = hide && !Library.showHidden ? browser.neighborOutside(ids) : ""
            const error = Library.setGamesValue(ids, "hidden", hide)
            if (error === "" && next !== "")
                browser.selectGame(next)
            showError(hide ? qsTr("Couldn't hide the games") : qsTr("Couldn't unhide the games"), error)
            break
        }
        }
    }

    function removeGame(game) {
        removeDialog.active = true
        removeDialog.item.ask(game, game.id === browser.selectedId ? browser.neighborOf(game.id) : "")
    }

    function hideGame(game) {
        if (game.hidden ?? false) {
            showError(qsTr("Couldn't unhide %1").arg(game.title), Library.unhideGame(game.id))
            return
        }
        const next = game.id === browser.selectedId && !Library.showHidden ? browser.neighborOf(game.id) : ""
        const error = Library.removeGame(game.id, false)
        if (error !== "") {
            showError(qsTr("Couldn't hide %1").arg(game.title), error)
            return
        }
        if (next !== "")
            browser.selectGame(next)
    }

    // What a call that returns its error, or nothing, had to say.
    function showError(title, error) {
        if (error !== "")
            toast.fail(title, error)
    }

    function uninstallGame(game) {
        if (game.installing ?? false) {
            cancelInstall(game)
            return
        }
        if (game.platform === "steam" && (game.steamUninstallable ?? false)) {
            steamUninstall.active = true
            steamUninstall.next = game.id === browser.selectedId ? browser.neighborOf(game.id) : ""
            steamUninstall.item.ask(game)
        } else if (game.platform === "epic" && (game.installed ?? false)) {
            epicUninstall.active = true
            epicUninstall.next = game.id === browser.selectedId ? browser.neighborOf(game.id) : ""
            epicUninstall.item.ask(game)
        } else if ((game.platform === "proton" || game.platform === "linux")
                   && ((game.flatpak ?? "") === "" || Library.flatpakScope(game.flatpak) === "user")) {
            protonUninstall.active = true
            protonUninstall.next = game.id === browser.selectedId ? browser.neighborOf(game.id) : ""
            protonUninstall.item.ask(game)
        } else if (Library.romUninstallInfo(game.id).fileName !== undefined && !(game.launcher ?? "")) {
            romUninstall.active = true
            romUninstall.next = game.id === browser.selectedId ? browser.neighborOf(game.id) : ""
            romUninstall.item.ask(game)
        }
    }

    Loader {
        id: epicUninstall
        property string next: ""
        active: false
        source: "views/EpicUninstall.qml"
    }
    Connections {
        target: epicUninstall.item
        function onDone(removedGame) {
            if (removedGame && epicUninstall.next !== "")
                browser.selectGame(epicUninstall.next)
        }
    }

    Loader {
        id: steamUninstall
        property string next: ""
        active: false
        source: "views/SteamUninstallPrompt.qml"
    }
    Connections {
        target: steamUninstall.item
        function onFailed(title, error) { toast.fail(title, error) }
        function onDone(removedGame) {
            if (removedGame && steamUninstall.next !== "")
                browser.selectGame(steamUninstall.next)
        }
    }

    Loader {
        id: romUninstall
        property string next: ""
        active: false
        source: "views/RomUninstall.qml"
    }
    Connections {
        target: romUninstall.item
        function onDone(removedGame) {
            if (removedGame && romUninstall.next !== "")
                browser.selectGame(romUninstall.next)
        }
    }

    Loader {
        id: removeDialog
        active: false
        source: "views/RemoveGameDialog.qml"
    }
    Connections {
        target: removeDialog.item
        function onRemoved(next) {
            if (next !== "")
                browser.selectGame(next)
        }
        function onFailed(error) { toast.fail(qsTr("Couldn't remove the game"), error) }
    }

    Loader {
        id: whatsNewDialog
        active: false
        source: "views/WhatsNewDialog.qml"
    }
    Connections {
        target: whatsNewDialog.item
        function onClosed() { browser.focusList() }
    }

    Loader {
        id: updatesDialog
        active: false
        source: "views/UpdatesDialog.qml"
    }
    Connections {
        target: updatesDialog.item
        function onClosed() { browser.focusList() }
        function onHandOff(ids, withApp) { window.updatesHandedOver(ids, withApp) }
        function onRestartFailed(title, error) { toast.fail(title, error) }
        function onUpdateSettingsRequested() { window.openSettingsAt("general", "updates") }
        function onGoToRequested(row) {
            updatesDialog.item.close()
            window.goToUpdate(row)
        }
    }

    Loader {
        id: notesDialog
        active: false
        source: "views/UpdatesDialog.qml"
    }
    Connections {
        target: notesDialog.item
        function onClosed() { browser.focusList() }
    }

    Loader {
        id: missingLibraryPrompt
        active: false
        source: "views/MissingLibraryPrompt.qml"
    }
    Connections {
        target: missingLibraryPrompt.item
        function onQuitRequested() {
            window.quitConfirmed = true
            Qt.quit()
        }
        function onContinued() { window.afterStartUp() }
    }

    Loader {
        id: quitPrompt
        active: false
        source: "views/QuitPrompt.qml"
    }
    Connections {
        target: quitPrompt.item
        function onClosed() { browser.focusList() }
        function onQuitConfirmed() {
            window.quitConfirmed = true
            if (GameRunner.legendary.stopAll()) {
                quitPrompt.item.stopping = true
                return
            }
            Qt.quit()
        }
    }
    Connections {
        target: GameRunner.legendary
        function onAllStopped() {
            if (window.quitConfirmed)
                Qt.quit()
        }
    }

    Loader {
        id: aboutDialog
        active: false
        source: "views/AboutDialog.qml"
    }
    Connections {
        target: aboutDialog.item
        function onClosed() { browser.focusList() }
        function onUpdateRequested() { window.openUpdate() }
    }

    // The bell, F6 and the logo menu's Notifications entry all end here. `pointer`: from a click, which animates; the
    // shortcut doesn't. It opens under the bell Notifications picks.
    function toggleNotifications(pointer) {
        const popover = notificationsLoader.item
        if (popover?.visible) {
            popover.instant = !pointer
            popover.close()
            return
        }
        // The press that closed it (a press outside closes it, then reaches the bell) doesn't open it again.
        if (popover && Date.now() - popover.closedAt < 200)
            return
        notificationsLoader.active = true
        const place = General.bellPlace
        const target = Overlay.overlay
        const rect = place === "toolbar" ? toolbar.bellRect(target) : place === "rail" ? rail.bellRect(target) : rail.logoRect(target)
        const shown = notificationsLoader.item
        shown.instant = !pointer
        shown.place = place
        shown.anchorRect = rect ?? Qt.rect(window.width / 2, 0, 0, Theme.layout.margin)
        shown.open()
    }

    Loader {
        id: notificationsLoader
        active: false
        source: "views/NotificationsPopover.qml"
    }
    // For the screenshot hooks.
    function notificationsPopover() { return notificationsLoader.item }
    Binding {
        target: notificationsLoader.item
        property: "checking"
        value: window.updateCheckAsked
    }
    Connections {
        target: notificationsLoader.item
        function onFailed(title, error) { toast.fail(title, error) }
        function onGameRequested(id) {
            notificationsLoader.item.close()
            window.revealWaitingGame(id)
        }
        function onGoToRequested(update) {
            notificationsLoader.item.close()
            window.goToUpdate(update)
        }
        function onNotesRequested(kind, item) {
            notificationsLoader.item.close()
            window.showReleaseNotes(kind, item)
        }
        function onUndoRequested() {
            notificationsLoader.item.close()
            window.askSteamUndo()
        }
        function onProblemsRequested() {
            notificationsLoader.item.close()
            window.openProblems()
        }
        function onBackupSettingsRequested() {
            notificationsLoader.item.close()
            window.openSettingsAt("library", "backup-library")
        }
        function onUpdateSettingsRequested() {
            notificationsLoader.item.close()
            window.openSettingsAt("general", "updates")
        }
        function onCheckRequested() { window.checkForUpdates() }
    }

    Loader {
        active: window.startedUp
        source: "views/NotificationFeed.qml"
    }

    // A game that waits for Steam or Heroic (the banner's and the notification center's Show).
    function revealWaitingGame(id) {
        if (id.startsWith("mod-manager:"))
            openSettingsAt("mod_managers")
        else if (id.startsWith("removed:") || id.startsWith("unprefix:"))
            askSteamUndo()
        else
            browser.revealGame(id)
    }

    function goToUpdate(update) {
        if (update.kind === "emulator")
            openSettingsAt("emulators", update.id)
        else if (update.kind === "manager")
            openSettingsAt("mod_managers")
        else
            browser.revealGame(update.gameId)
    }

    // The release notes of an item in the notification center, in the dialog that reads them.
    function showReleaseNotes(kind, item) {
        if (kind === "app")
            openUpdate()
        else if (kind === "one")
            openUpdatesFromCenter(item.id)
        else if (kind === "all")
            openUpdatesFromCenter("")
        else if (kind === "recent")
            openNotesReadOnly(item)
    }

    // The notes of one update (`id`) or every waiting one (""), whose Update comes back to the notification center.
    function openUpdatesFromCenter(id) {
        updatesDialog.active = true
        updatesDialog.item.showFromCenter(id)
    }

    // For the screenshot hooks.
    function updatesDialogItem() { return updatesDialog.item }

    // A Recent "Updated ..." entry's notes, read-only. Its own dialog, so updates running in the other stay as they are.
    function openNotesReadOnly(entry) {
        notesDialog.active = true
        notesDialog.item.showReadOnly(entry)
    }

    // What the notes dialog's Update hands over: the notification center opens again and does these updates.
    function updatesHandedOver(ids, withApp) {
        toggleNotifications(true)
        notificationsLoader.item?.enqueue(ids, withApp)
    }

    function openProblems() {
        problemsDialog.active = true
        problemsDialog.item.open()
    }

    Loader {
        id: problemsDialog
        active: false
        source: "views/ProblemsDialog.qml"
    }
    Connections {
        target: problemsDialog.item
        function onClosed() { browser.focusList() }
        function onToastsHandedOver(toasts) {
            for (const t of toasts)
                toast.push(t)
        }
    }

    Loader {
        id: updateDialog
        active: false
        source: "views/UpdateDialog.qml"
    }
    Connections {
        target: updateDialog.item
        function onClosed() { browser.focusList() }
        function onRestartFailed(title, error) { toast.fail(title, error) }
    }

    // Installing a Windows game from its installer: the question, the install dialog, the installer's run and the
    // picker that finishes it. All load on first use.
    property var installWindows: ({})

    function installRunForScreenshot(id) {
        window.runInstaller(id)
    }
    // "<file>", then ";"-joined steps: "umu", "steam", "windows" (switches Show the installer's windows), "folder=<path>".
    function installDialogForScreenshot(spec) {
        const [file, ...steps] = spec.split(";")
        window.installFrom(file)
        for (const step of steps)
            installDialog.item.stepForScreenshot(step)
    }
    function installFinishForScreenshot(id) {
        window.finishInstall(Library.gameWithId(id))
    }
    // "<game id>", then ";"-joined steps: "files" and "prefix" (switch those ticks), "run".
    function installCancelForScreenshot(spec) {
        const [id, ...steps] = spec.split(";")
        window.cancelInstall(Library.gameWithId(id))
        for (const step of steps)
            installCancel.item.stepForScreenshot(step)
    }

    function installFrom(file) {
        installDialog.active = true
        installDialog.item.openFor(file)
    }

    function runInstaller(id) {
        const r = GameRunner.runInstaller(id, installWindows[id] ?? true)
        if (r.error)
            toast.fail(r.title, r.error)
    }

    function finishInstall(game) {
        installFinish.active = true
        installFinish.item.ask(game)
    }

    function cancelInstall(game) {
        installCancel.active = true
        installCancel.next = game.id === browser.selectedId ? browser.neighborOf(game.id) : ""
        installCancel.item.ask(game)
    }

    Loader {
        id: installerPrompt
        active: false
        source: "views/InstallerPrompt.qml"
    }
    Connections {
        target: installerPrompt.item
        function onInstall(file) { window.installFrom(file) }
        function onAddAsGame(file) { editorLoader.item.openForFile(file, true) }
        function onClosed() { browser.focusList() }
    }

    Loader {
        id: installDialog
        active: false
        source: "views/InstallGameDialog.qml"
    }
    Connections {
        target: installDialog.item
        function onAdded(id, showWindows) {
            const map = Object.assign({}, window.installWindows)
            map[id] = showWindows
            window.installWindows = map
            browser.selectGame(id)
            window.runInstaller(id)
        }
        function onClosed() { browser.focusList() }
    }

    Loader {
        id: installFinish
        active: false
        source: "views/InstallFinishDialog.qml"
    }
    Connections {
        target: installFinish.item
        function onPicked(id, trashError) {
            browser.selectGame(id)
            if (trashError !== "")
                toast.fail(qsTr("Couldn't move the installer to the trash"), trashError)
        }
        function onRunAgain(id) { window.runInstaller(id) }
        function onCancelInstall(id) { window.cancelInstall(Library.gameWithId(id)) }
        function onClosed() { browser.focusList() }
    }
    Connections {
        target: GameRunner
        function onInstallerEnded(id, result) {
            if (result.outcome === "stopped")
                return
            const game = Library.gameWithId(id)
            if (game.installing ?? false)
                window.finishInstall(game)
        }
    }

    Loader {
        id: installCancel
        property string next: ""
        active: false
        source: "views/InstallCancel.qml"
    }
    Connections {
        target: installCancel.item
        function onDone() {
            if (installCancel.next !== "")
                browser.selectGame(installCancel.next)
        }
        function onClosed() { browser.focusList() }
    }

    Loader {
        id: protonUninstall
        property string next: ""
        active: false
        source: "views/ProtonUninstall.qml"
    }
    Connections {
        target: protonUninstall.item
        function onDone(removedGame) {
            if (removedGame && protonUninstall.next !== "")
                browser.selectGame(protonUninstall.next)
        }
    }

    readonly property var setupActions: setupGuide.active ? ["toggle_fullscreen", "quit"] : null

    ActionShortcuts {
        scope: "main"
        only: window.setupActions
    }

    Connections {
        target: Actions
        function onTriggered(name, target) {
            if (target === window && (window.setupActions === null || window.setupActions.includes(name)))
                window.run(name)
        }
    }

    // The window is made from a Component that nothing keeps, so a later step can let Qt
    // drop the compiled file with it.
    function createWindow(url) {
        const component = Qt.createComponent(url)
        if (component.status !== Component.Ready) {
            console.warn(component.errorString())
            return null
        }
        return component.createObject(window)
    }

    width: WindowState.width("main", 1600)
    height: WindowState.height("main", 950)
    // The details go compact long before this (details.compact_width).
    minimumWidth: Theme.rail.width + Theme.list.width + Theme.details.marginLeft + Theme.details.minWidth
                  + Theme.details.compactMarginRight
    minimumHeight: 600
    visibility: General.startedFullscreen ? Window.FullScreen
              : WindowState.maximized("main") ? Window.Maximized : Window.Windowed
    Component.onCompleted: WindowState.track(this, "main")
    title: qsTr("Lattis")
    color: Theme.palette.background
    flags: Qt.Window | Qt.FramelessWindowHint

    font.pixelSize: Theme.font.size
    font.family: Theme.font.family !== "" ? Theme.font.family : Qt.application.font.family

    palette.toolTipBase: Theme.tooltip.background
    palette.toolTipText: Theme.tooltip.text
    palette.dark: Theme.tooltip.border
    palette.highlight: Theme.palette.accent
    palette.highlightedText: Theme.palette.onAccent

    // Every tooltip is the attached ToolTip's one instance, shared by all windows of the engine, and
    // the style's has no transitions. Made after the first frame, which making it would delay.
    Item {
        id: tooltipHost

        Component {
            id: tooltipBackground
            Rectangle {
                radius: Theme.radius.tiny
                color: Theme.tooltip.background
                border.color: Theme.tooltip.border
                border.width: Theme.tooltip.borderWidth
            }
        }
        Transition {
            id: tooltipEnter
            MotionNumber { property: "opacity"; from: 0; to: 1 }
        }
        Transition {
            id: tooltipExit
            MotionNumber { property: "opacity"; to: 0 }
        }
        Connections {
            id: tooltipSetup
            target: window
            function onFrameSwapped() {
                tooltipSetup.enabled = false
                tooltipHost.ToolTip.toolTip.enter = tooltipEnter
                tooltipHost.ToolTip.toolTip.exit = tooltipExit
                // Tooltips show lookup summaries and names; none uses markup.
                tooltipHost.ToolTip.toolTip.contentItem.textFormat = Text.PlainText
                tooltipHost.ToolTip.toolTip.background = tooltipBackground.createObject(tooltipHost)
            }
        }
    }

    // The grid's backdrop follows the selection after the hero's delay, so holding an arrow key doesn't decode every image on the way.
    readonly property var gridCurrent: gridLoader.item?.currentGame ?? ({})
    property var gridHeroGame: ({})
    onGridCurrentChanged: {
        if (gridHeroGame.id === undefined || Theme.hero.loadDelay === 0)
            gridHeroGame = gridCurrent
        else
            gridHeroTimer.restart()
    }
    Timer {
        id: gridHeroTimer
        interval: Theme.hero.loadDelay
        onTriggered: window.gridHeroGame = window.gridCurrent
    }

    // What the view switch grabs: everything the switch changes, under the toolbar and window controls.
    Item {
        id: viewArea
        anchors.fill: parent

        Loader {
            id: frostBlur
            active: Theme.frost.enabled || window.pageBackdrop
            sourceComponent: FrostBlur { backdrop: backdropArea }
        }

        Item {
            id: backdropArea
            anchors.fill: parent

            // Window background gradient; when backgroundEnd equals background this is flat,
            // and the ApplicationWindow.color above provides the same solid fill at no extra cost.
            Surface {
                anchors.fill: parent
                fill: Theme.palette.background
                fillEnd: Theme.palette.backgroundEnd
                direction: Theme.palette.gradientDirection
            }

            Backdrop {
                readonly property bool on: window.gridView ? Theme.grid.backdropEnabled : Theme.backdrop.enabled
                visible: on && (!window.pageCovering || Theme.backdrop.pages)
                instant: window.pageCovering
                x: Theme.backdrop.area === "details" && !window.gridView && !window.pageBackdrop ? listDetails.x : 0
                width: parent.width - x
                height: parent.height * heightFraction
                heightFraction: window.gridView ? Theme.grid.backdropHeight : Theme.backdrop.height
                // By the open page, not pageBackdrop: that lasts through the fade-out, so the game page came back
                // under the page's dimmer backdrop and only then eased to its own.
                strength: Theme.backdrop.pages && window.openPage !== "" ? Theme.backdrop.pagesOpacity
                    : window.gridView ? Theme.grid.backdropOpacity : Theme.backdrop.opacity
                // The library still shows under a page fading in, so the change can't be a jump.
                Behavior on strength { enabled: Motion.fades; MotionNumber { fade: true; speed: "normal" } }
                saturation: window.gridView ? Theme.grid.backdropSaturation : Theme.backdrop.saturation
                blurAmount: window.gridView ? Theme.grid.backdropBlur : Theme.backdrop.blur
                fadeStart: window.gridView ? Theme.grid.backdropFadeStart : Theme.backdrop.fadeStart
                lightLimit: window.gridView ? Theme.grid.backdropLightLimit : Theme.backdrop.lightLimit
                game: !on ? ({})
                    : window.gridView && !window.gamePageOpen ? window.gridHeroGame
                    : (details?.shownHeroGame ?? ({}))
            }
        }

        RowLayout {
            id: libraryLayout
            anchors.fill: parent
            spacing: 0
            enabled: !setupGuide.active
            visible: (!window.pageCovering || window.viewsUnderPage) && !window.gamePageCovering
            // Gone before the game page is halfway in.
            opacity: 1 - Math.min(1, window.gamePageShown / 0.6)
            // Without a layer the panel's cards fade over the covers fading behind them and stack.
            layer.enabled: opacity > 0 && opacity < 1

            Rail {
                id: rail
                // Above the list, which reaches into the rail's slot while the rail is hidden, so the logo stays on top.
                z: 1
                startedUp: window.startedUp
                bellOpen: window.notificationsOpen
                Layout.fillHeight: true
                Layout.preferredWidth: Theme.rail.width
                onAddGame: window.addGame()
                onOpenSettings: window.openSettings()
                onAction: name => name === "notifications" ? window.toggleNotifications(true) : window.run(name)
                onEditTheme: window.openSettingsAt("appearance")
                onFailed: (title, error) => toast.fail(title, error)
                onUndoable: (text, link) => toast.show(text, link)
                onEditPlatform: id => window.openSettingsAt("platforms", id)
                onEditCollection: id => window.browser.askCollection("edit", id, [])
            }

            Loader {
                id: gridLoader
                active: window.gridView
                visible: active
                Layout.fillWidth: true
                Layout.fillHeight: true
                transform: Translate { y: window.viewRise }
                opacity: window.viewShown
                layer.enabled: opacity > 0 && opacity < 1
                source: "views/GameGrid.qml"
                onLoaded: {
                    // Start from the list's selection; the grid's first own pick replaces these.
                    item.selectedId = gameList.selectedId
                    item.selection = gameList.selection
                    item.pickFirst = gameList.pickFirst
                    // Its Component.onCompleted already synced to the stored game, which a temporary view may have replaced.
                    item.syncSelection()
                    window.gridSelection = { id: item.selectedId, ids: Object.keys(item.selection) }
                }
            }

            Binding { target: gridLoader.item; property: "coverFades"; value: !window.viewCovered }
            Binding { target: gridLoader.item; property: "toolbarLeft"; value: toolbar.visible ? toolbar.x - gridLoader.x : -1 }

            Connections {
                target: gridLoader.item
                function onSelectedIdChanged() { window.gridSelection = { id: target.selectedId, ids: Object.keys(target.selection) } }
                function onSelectionChanged() { window.gridSelection = { id: target.selectedId, ids: Object.keys(target.selection) } }
                function onLaunchRequested() { window.launch(target.currentGame) }
                function onStopRequested() { window.askForceClose(target.currentGame) }
                function onMessage(text) { toast.show(text) }
                function onFailed(title, error) { toast.fail(title, error) }
                function onEmulatorMessage(title, text, gameId) { window.showEmulatorMessage(title, text, gameId) }
                function onGameAction(name, game) { window.runOn(name, game) }
                function onGamesAction(name, ids) { window.runOnMany(name, ids) }
                function onModManagerRequested(id) { window.openModManager(id) }
                function onEditRequested() { window.editGame(target.currentGame.id) }
                function onHistoryRequested() { window.openPlayHistory(target.currentGame) }
                function onCustomizeRequested() { window.openSettingsAt("game_page") }
                function onPageRequested() { window.setGamePageOpen(true) }
            }

            GameList {
                id: gameList
                visible: !window.gridView
                reach: General.railHidden ? Theme.rail.width + Theme.list.padding - Theme.rail.containerMargin - Theme.list.railHiddenMargin
                                          : Theme.list.padding - Theme.list.railMargin
                bleed: General.railHidden ? Theme.rail.width : 0
                extraTop: General.railHidden ? Theme.list.railHiddenTopMargin : Theme.list.railTopMargin
                transform: Translate { y: window.viewRise }
                opacity: window.viewShown
                layer.enabled: opacity > 0 && opacity < 1
                Layout.fillHeight: true
                Layout.preferredWidth: Theme.list.width
                onLaunchRequested: window.launch(currentGame)
                onMessage: text => toast.show(text)
                onFailed: (title, error) => toast.fail(title, error)
                onGameAction: (name, game) => window.runOn(name, game)
                onGamesAction: (name, ids) => window.runOnMany(name, ids)
                onModManagerRequested: id => window.openModManager(id)
            }

            Loader {
                id: listDetails
                active: !window.gridView
                visible: active
                Layout.fillWidth: true
                Layout.fillHeight: true
                transform: Translate { y: window.viewRise }
                opacity: window.viewShown
                layer.enabled: opacity > 0 && opacity < 1
                sourceComponent: detailsComponent
            }
        }
    }

    Component {
        id: detailsComponent

        GameDetails {
            game: browser.currentGame
            allCollapsed: browser.allCollapsed
            dragReserve: windowControls.width + 2 * Theme.windowControls.margin
            startedUp: window.startedUp
            heroEntering: window.viewCovered
            covered: window.pageCovering
            onLaunchRequested: window.launch(game)
            onStopRequested: window.askForceClose(game)
            onMessage: text => toast.show(text)
            onFailed: (title, error) => toast.fail(title, error)
            onGameRequested: gameId => browser.selectGame(gameId)
            onEmulatorMessage: (title, text, gameId) => window.showEmulatorMessage(title, text, gameId)
            onClicked: {
                browser.clearSelection()
                browser.focusList()
            }
            onEditRequested: window.editGame(game.id)
            onAddRequested: window.addGame()
            onHistoryRequested: window.openPlayHistory(game)
            onMenuRequested: button => browser.openMenuBelow(Library.rowOfGame(game.id), button)
            onCustomizeRequested: window.openSettingsAt("game_page")
            onGalleryRequested: id => window.setGalleryOpen(true, id)
            onModManagerRequested: id => window.openModManager(id)
            onRunInPrefixRequested: game => window.runInPrefix(game)
        }
    }

    Item {
        id: viewCover
        property var pending: null
        property var grab: null
        anchors.fill: parent
        visible: opacity > 0
        opacity: 0
        // Blurring as it fades, the old view melts into the new one instead of the two showing
        // sharp over each other.
        layer.enabled: visible && Theme.motion.viewSwitchBlur > 0
        layer.effect: MultiEffect {
            blurEnabled: true
            blurMax: Theme.motion.viewSwitchBlur
            blur: 1 - viewCover.opacity
        }

        // The grab is see-through wherever nothing was drawn.
        Rectangle {
            anchors.fill: parent
            color: window.color
        }

        Image {
            id: viewSnapshot
            anchors.fill: parent
            cache: false
            fillMode: Image.Stretch
            onStatusChanged: {
                if (viewCover.pending === null)
                    return
                if (status === Image.Ready) {
                    window.coverView()
                } else if (status === Image.Error) {
                    const apply = viewCover.pending
                    viewCover.pending = null
                    viewCover.grab = null
                    apply()
                }
            }
        }
    }

    FrameAnimation {
        id: viewWait
        property real since: 0
        onTriggered: {
            if (window.newViewReady() || Date.now() - since >= Theme.motion.viewSwitchWait)
                window.revealView()
        }
    }

    // Drawn under the page for its last frames, so the first frame of the fade doesn't also upload
    // every cover and stall.
    property bool viewsUnderPage: false

    FrameAnimation {
        id: pageWait
        property var close: null
        property var ready: null
        property real since: 0
        property int settle: 0
        onTriggered: {
            if (settle === 0 && !ready() && Date.now() - since < Theme.motion.viewSwitchWait)
                return
            window.viewsUnderPage = true
            if (++settle < 3)
                return
            stop()
            settle = 0
            close()
            window.viewsUnderPage = false
        }
    }

    // The old view goes, then the new one comes: crossfaded, two full layouts showed through each other.
    SequentialAnimation {
        id: viewReveal
        onFinished: {
            viewSnapshot.source = ""
            viewCover.grab = null
        }
        // Linear, as the theme's curves drop a third of a large fade in its first frame.
        MotionNumber { target: viewCover; property: "opacity"; from: 1; to: 0; linear: true }
        ParallelAnimation {
            MotionNumber { target: window; property: "viewShown"; to: 1; fade: true; speed: "normal"; linear: true }
            MotionNumber { target: window; property: "viewRise"; to: 0; speed: "normal" }
        }
    }

    SequentialAnimation {
        id: pageReveal
        PauseAnimation { duration: Motion.fadeDuration(Motion.speedMs("fast")) }
        ParallelAnimation {
            MotionNumber { target: window; property: "viewShown"; to: 1; fade: true; speed: "normal"; linear: true }
            MotionNumber { target: window; property: "viewRise"; to: 0; speed: "normal" }
        }
        ScriptAction { script: window.pageFastOut = false }
    }

    // Its own stacking context, so a page can drop below the other without going under the game page.
    Item {
        anchors.fill: parent

        Loader {
            id: statsPage
            anchors.fill: parent
            active: false
            z: window.pageOnTop === "stats" ? 1 : 0
            visible: opacity > 0
            opacity: window.statsOpen || window.pageBelow === "stats" ? 1 : 0
            onOpacityChanged: if (opacity === 1 && window.statsOpen) window.pageBelow = ""
            // Without a layer each card fades on its own over the fading background, so the cards
            // stack to look more solid and the background seems to go first.
            layer.enabled: opacity > 0 && opacity < 1
            // Hidden pages get no input anyway; staying enabled keeps their buttons from fading up from the
            // disabled look as the page fades in, or dimming on the page left below during a switch.
            enabled: (window.statsOpen || window.pageBelow === "stats" || opacity === 0) && !setupGuide.active
            source: "views/StatsPage.qml"

            Behavior on opacity {
                enabled: Motion.fades
                MotionNumber { fade: true; speed: window.pageFastOut ? "fast" : "normal"; linear: true }
            }
        }
        Binding {
            target: statsPage.item
            property: "dragReserve"
            value: windowControls.width + 2 * Theme.windowControls.margin
        }
        Connections {
            target: statsPage.item
            function onCloseRequested() { window.setStatsOpen(false) }
            function onGameRequested(id) { window.closePageOnGame(id, () => window.setStatsOpen(false)) }
        }

        Loader {
            id: overviewPage
            anchors.fill: parent
            active: false
            z: window.pageOnTop === "overview" ? 1 : 0
            visible: opacity > 0
            opacity: window.overviewOpen || window.pageBelow === "overview" ? 1 : 0
            onOpacityChanged: if (opacity === 1 && window.overviewOpen) window.pageBelow = ""
            layer.enabled: opacity > 0 && opacity < 1
            enabled: (window.overviewOpen || window.pageBelow === "overview" || opacity === 0) && !setupGuide.active
            source: "views/OverviewPage.qml"
            onLoaded: if (!window.overviewOpen) item.warmUp()

            Behavior on opacity {
                enabled: Motion.fades
                MotionNumber { fade: true; speed: window.pageFastOut ? "fast" : "normal"; linear: true }
            }
        }
        Binding {
            target: overviewPage.item
            property: "dragReserve"
            value: windowControls.width + 2 * Theme.windowControls.margin
        }
        Connections {
            target: overviewPage.item
            function onCloseRequested() { window.setOverviewOpen(false) }
            function onStatsRequested() { window.setStatsOpen(true) }
            function onFailed(title, error) { toast.fail(title, error) }
            function onUndoOffered(text, link) { toast.show(text, link) }
            function onFilterRequested(platform, statuses, tags, label) {
                Library.showTemporary(label, { platform, statuses, tags })
                window.setOverviewOpen(false)
            }
            function onYearRequested(year) {
                Library.showTemporary(String(year), { yearFrom: year, yearTo: year })
                window.setOverviewOpen(false)
            }
            function onGameActionRequested(name, game) { window.runOn(name, game) }
            function onModManagerRequested(id) { window.openModManager(id) }
            function onNewTagRequested(ids) { window.browser.askNewTag(ids) }
            function onNewCollectionRequested(ids) { window.browser.askCollection("new", "", ids) }
            function onAllBySizeRequested() {
                Library.showTemporary(qsTr("Largest games"), { installedOnly: true, sort: "size", descending: true })
                window.setOverviewOpen(false)
            }
            function onAllRecentRequested(mode) {
                const added = mode === "recently_added"
                const spec = { installedOnly: !added, sort: added ? "added" : "last_played", descending: true }
                // Ungrouped, so the newest games come first rather than the newest of each group.
                if (added)
                    spec.groupBy = "none"
                Library.showTemporary(added ? qsTr("Recently added") : qsTr("Continue playing"), spec)
                window.changeView("grid", true)
                window.setOverviewOpen(false)
            }
            function onPlayRequested(id) { window.launch(Library.gameWithId(id)) }
            function onPropertiesRequested(id) { window.editGame(id) }
            function onGameRequested(id) { window.closePageOnGame(id, () => window.setOverviewOpen(false)) }
            function onAttentionRequested(kind) {
                switch (kind) {
                case "neverBackedUp": GameSaves.backUpAll(); break
                case "missingArt":
                case "missingInfo": window.openBulkLookup(window); break
                case "updates":
                    Library.showTemporary(qsTr("Steam games"), { platform: "steam" })
                    window.setOverviewOpen(false)
                    break
                case "romsNotFound": window.openSettingsAt("platforms"); break
                case "emulatorsMissing": window.openSettingsAt("emulators"); break
                }
            }
        }

        Connections {
            target: GameSaves
            function onBackedUpAll(failure, written) {
                if (!window.overviewOpen || GameSaves.message === "")
                    return
                if (failure !== "")
                    toast.fail(failure, GameSaves.message)
                else
                    toast.show(GameSaves.message, written ? window.toastAction({ kind: "openPath", path: SavesSettings.folder }) : null)
            }
        }

        Loader {
            id: galleryPage
            anchors.fill: parent
            active: false
            z: window.pageOnTop === "gallery" ? 1 : 0
            visible: opacity > 0
            opacity: window.galleryOpen || window.pageBelow === "gallery" ? 1 : 0
            onOpacityChanged: if (opacity === 1 && window.galleryOpen) window.pageBelow = ""
            layer.enabled: opacity > 0 && opacity < 1
            enabled: (window.galleryOpen || window.pageBelow === "gallery" || opacity === 0) && !setupGuide.active
            source: "views/GalleryPage.qml"

            Behavior on opacity {
                enabled: Motion.fades
                MotionNumber { fade: true; speed: window.pageFastOut ? "fast" : "normal"; linear: true }
            }
        }
        Binding {
            target: galleryPage.item
            property: "dragReserve"
            value: windowControls.width + 2 * Theme.windowControls.margin
        }
        Connections {
            target: galleryPage.item
            function onCloseRequested() { window.setGalleryOpen(false) }
            function onFailed(title, error) { toast.fail(title, error) }
            function onGameRequested(id) { window.closePageOnGame(id, () => window.setGalleryOpen(false)) }
        }

        FocusScope {
            id: gamePage
            anchors.fill: parent
            visible: opacity > 0
            // Starts once the grid is mostly gone.
            opacity: Math.max(0, (window.gamePageShown - 0.4) / 0.6)
            layer.enabled: opacity > 0 && opacity < 1
            enabled: !setupGuide.active
            Keys.onEscapePressed: window.setGamePageOpen(false)
            // Squared, the rise settles as the fade ends, and the sink on closing comes from the same curve,
            // so turning back halfway doesn't jump.
            transform: Translate {
                y: Motion.on ? Theme.details.pageOffset * Math.pow(1 - gamePage.opacity, 2) : 0
            }

            Loader {
                id: pageDetails
                anchors.fill: parent
                active: false
                sourceComponent: detailsComponent
            }

            ChromeButton {
                x: Theme.layout.margin
                y: Theme.layout.margin
                icon: Icons.arrowUp
                iconRotation: -90
                label: qsTr("Back to games")
                tip: qsTr("Back to games (Esc)")
                onClicked: window.setGamePageOpen(false)
            }
        }
    }

    // A click anywhere outside the list clears a multi-selection. Passive, so the click still
    // reaches what it landed on.
    TapHandler {
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        gesturePolicy: TapHandler.ReleaseWithinBounds
        grabPermissions: PointerHandler.ApprovesTakeOverByAnything
        enabled: browser.selectionCount > 0
        onTapped: eventPoint => {
            if (!browser.contains(browser.mapFromItem(null, eventPoint.scenePosition)))
                browser.clearSelection()
        }
    }

    TopToolbar {
        id: toolbar
        Component.onCompleted: window.toolbarHovered = Qt.binding(() => toolbar.hovered)
        // In the grid it glides between the grid's edge and the game page's as the page comes and goes.
        readonly property real pageTurn: window.gamePageShown * window.gamePageShown * (3 - 2 * window.gamePageShown)
        readonly property real low: window.gridView
                                    ? (1 - pageTurn) * ((General.railHidden ? 0 : Theme.rail.width) + Theme.grid.margin)
                                      + pageTurn * Theme.details.marginLeft
                                    : listDetails.x + Theme.details.marginLeft
        readonly property real high: panelButton.visible ? panelButton.x - Theme.layout.spacing
                                   : windowControls.visible ? windowControls.x - Theme.layout.spacing
                                                            : window.width - Theme.layout.margin
        x: high - low < width ? low + (high - low - width) / 2
                              : Math.max(low, Math.min(high - width, (window.width - width) / 2))
        y: Theme.toolbar.marginTop
        started: window.startedUp
        bellOpen: window.notificationsOpen
        checkedButton: window.statsOpen ? "play_statistics" : window.galleryOpen ? "gallery" : window.overviewOpen ? "overview" : ""
        onTriggered: name => name === "notifications" ? window.toggleNotifications(true) : window.run(name)
        onFailed: (title, error) => toast.fail(title, error)
    }

    // Right of the toolbar, the same spot in the list and the grid.
    TopNotices {
        id: notices
        Component.onCompleted: window.noticesHovered = Qt.binding(() => notices.hovered)
        // Hidden for now: the notification center lists the same notices.
        visible: false
        x: toolbar.x + toolbar.width + Theme.layout.spacing
        y: Theme.layout.margin
        width: Math.max(0, toolbar.high - x)
        height: Theme.layout.toolbarHeight
        startedUp: window.startedUp
        onFailed: (title, error) => toast.fail(title, error)
        onUndoRequested: window.askSteamUndo()
        onGameRequested: id => window.revealWaitingGame(id)
    }

    Loader {
        id: setupGuide
        property bool reopened: false
        anchors.fill: parent
        active: false
        source: "views/SetupGuide.qml"
    }
    Binding {
        target: setupGuide.item
        property: "reopened"
        value: setupGuide.reopened
    }
    Binding {
        target: setupGuide.item
        property: "dragReserve"
        value: windowControls.width + 2 * Theme.windowControls.margin
    }
    Connections {
        target: setupGuide.item
        function onFailed(title, error) { toast.fail(title, error) }
        function onClosed() {
            Qt.callLater(() => {
                setupGuide.active = false
                browser.focusList()
            })
        }
    }

    // The LATTIS_* hooks' functions, which src/app/testhooks.cpp asks for: a normal start doesn't load them.
    function testHooks() {
        if (testHooksLoader.status === Loader.Null)
            testHooksLoader.setSource("TestHooks.qml", { window, rail, toolbar, editorLoader, statsPage, overviewPage,
                                                         galleryPage, setupGuide, toast, addDialog })
        return testHooksLoader.item
    }

    Loader {
        id: testHooksLoader
        anchors.fill: parent
    }

    ToastStack {
        id: toast
        leftInset: General.railHidden ? 0 : Theme.rail.width
        anchors.bottom: parent.bottom
        anchors.bottomMargin: edge
    }

    WindowControls {
        id: windowControls
        panel: true
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: Theme.windowControls.margin
    }

    Rectangle {
        id: panelButton
        visible: window.gridView && libraryLayout.opacity > 0 && !setupGuide.active
        opacity: libraryLayout.opacity
        // Next to the first button, a spacing away like the buttons are from each other, unless the
        // controls have a panel of their own, which it then stays outside of.
        x: (windowControls.visible ? windowControls.x + (Theme.windowControls.background.a === 0 ? windowControls.padding : 0)
                                   : window.width - Theme.windowControls.margin) - width - Theme.windowControls.spacing
        y: windowControls.y + (windowControls.height - height) / 2
        width: Theme.windowControls.size
        height: Theme.windowControls.size
        radius: Theme.windowControls.radius
        color: panelMouse.containsMouse ? Theme.windowControls.hoverBackground : Qt.alpha(Theme.windowControls.hoverBackground, 0)
        Behavior on color { enabled: Motion.fades; MotionColor {} }

        Icon {
            anchors.centerIn: parent
            path: Icons.layoutSidebarRight
            size: Theme.windowControls.iconSize
            strokeWidth: Theme.windowControls.iconStroke
            color: Theme.windowControls.icon
        }
        MouseArea {
            id: panelMouse
            anchors.fill: parent
            enabled: !window.gamePageOpen
            hoverEnabled: true
            onClicked: window.run("toggle_grid_panel")
        }
        ToolTip.visible: panelMouse.containsMouse
        ToolTip.delay: Theme.tooltip.delay
        ToolTip.text: Actions.tip(General.gridPanel ? qsTr("Hide panel") : qsTr("Show panel"), Actions.keys.toggle_grid_panel)
    }

    WindowFrame {}
}
