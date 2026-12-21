pragma ComponentBehavior: Bound
import QtCore
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "../components/Args.js" as Args

// See docs/code/qml.md.
Item {
    id: root

    readonly property bool isOpen: dialog.visible
    property var game: ({})
    property bool adding: false
    property var pick: ({})
    readonly property bool addingProgram: adding && (pick.proton ?? false)
    readonly property bool steamGame: !adding && game.platform === "steam"
    readonly property bool protonGame: adding ? addingProgram : game.platform === "proton"
    // What runs a Proton game: Steam, or umu-launcher with no shortcut in Steam. The draft, until Save.
    property string runWith: "steam"
    property var umuInfo: ({ tools: [], missing: "", steamFound: true, defaultRunWith: "steam" })
    readonly property bool umuGame: protonGame && runWith === "umu"
    readonly property bool onSteam: steamGame || (protonGame && !umuGame)
    // Saving a switch to umu asks first; the answer holds until the editor shows another game.
    property bool umuConfirmed: false
    readonly property bool heroicGame: !adding && game.launcher === "heroic"
    readonly property bool addingLinux: adding && (pick.linux ?? false)
    readonly property bool linuxGame: adding ? addingLinux : game.platform === "linux"
    readonly property bool programGame: protonGame || linuxGame
    // A Flatpak app has its id where another program has its file and folders.
    readonly property string flatpakId: (adding ? pick.flatpak : game.flatpak) ?? ""
    readonly property bool flatpakGame: linuxGame && flatpakId !== ""
    readonly property var platformChoices: !adding ? [] : pick.platforms.length > 0 ? pick.choices.filter(c => c.runs)
                                                                                    : pick.choices
    readonly property string platformId: adding ? (platformBox.currentIndex >= 0
                                                   ? platformChoices[platformBox.currentIndex].id : "")
                                                : (game.platform ?? "")
    readonly property var statuses: [
        { id: "", name: qsTr("No status") },
        { id: "not_started", name: qsTr("Backlog") },
        { id: "playing", name: qsTr("Playing") },
        { id: "finished", name: qsTr("Finished") },
        { id: "completed", name: qsTr("Completed") },
        { id: "dropped", name: qsTr("Dropped") }
    ]
    property string newRom: ""
    readonly property var newRomOwner: {
        if (newRom === "")
            return null
        const pick = Library.inspectRom(newRom)
        if (pick.existing === "" || pick.existing === game.id)
            return null
        return { id: pick.existing, title: Library.gameForEditing(pick.existing).title ?? pick.fileName }
    }
    readonly property string romShown: adding ? (pick.path ?? "")
        : newRom !== "" ? decodeURIComponent(newRom.replace(/^file:\/\//, ""))
        : (game.romPath || (game.romKey ? (game.romWritten ?? "") : ""))
    readonly property bool locating: !adding && !(game.romKey ?? false) && (game.romPath ?? "") === ""

    readonly property bool romGame: (adding && !addingProgram && !addingLinux) || (game.rom ?? false)
    readonly property var emulators: adding ? Library.emulatorChoices(platformId)
                                            : { choices: game.emulators ?? [], defaultEmulator: game.defaultEmulator ?? "" }
    readonly property string emulatorId: emulatorBox.currentIndex > 0
                                         ? emulators.choices[emulatorBox.currentIndex - 1].id : ""
    readonly property var emulator: emulators.choices.find(c => c.id === emulatorId) ?? null

    property string newExe: ""
    property string newStartDir: ""
    property bool startDirCleared: false
    property string newInstallDir: ""
    property var newSavePaths: null
    readonly property var savePathsShown: newSavePaths ?? game.savePaths ?? []
    property var newMediaFolders: null
    readonly property var mediaFoldersShown: newMediaFolders ?? game.mediaFolders ?? []
    readonly property bool mediaGame: !adding && (onSteam || umuGame || linuxGame || romGame)
    readonly property bool backupGame: !adding && (onSteam || umuGame || linuxGame || romGame || game.platform === "epic")
    readonly property string exeShown: newExe !== "" ? newExe : (game.exePath || game.exe || "")
    readonly property string startDirShown: startDirCleared ? "" : newStartDir !== "" ? newStartDir : (game.startDir ?? "")
    property bool shortcutQueued: false

    // The Updates card's fields. The baseline is the game's own keys, else the AppImage's (shown as the source).
    readonly property bool dialogOpened: dialog.opened
    readonly property bool appImageGame: !adding && (game.appImage ?? false)
    readonly property bool updOwn: (game.updateSource ?? "") !== ""
    readonly property var updBase: updOwn ? { source: game.updateSource, asset: game.updateAsset ?? "",
                                              pre: game.updatePrereleases ?? false }
        : { source: game.embeddedSource?.source ?? "", asset: game.embeddedSource?.asset ?? "",
            pre: game.embeddedSource?.prereleases ?? false }
    readonly property string updId: game.id ?? ""
    readonly property string updTitle: game.title ?? ""
    readonly property bool updManager: false
    readonly property var updEmbedded: game.embeddedSource
    readonly property bool updCanInstall: true
    property string updSource: ""
    property string updAsset: ""
    property bool updPre: false
    // "Use the AppImage's" was clicked while the game has its own keys: Save removes them.
    property bool updReset: false
    // What Check now was last asked with, so an answer isn't shown for fields edited since.
    property string updCheckedWith: ""
    readonly property string updKey: updSource.trim() + "|" + updAsset.trim() + "|" + updPre
    readonly property bool updDirty: updSource.trim() !== updBase.source || updAsset.trim() !== updBase.asset
                                     || updPre !== updBase.pre
    readonly property bool updFromAppImage: appImageGame && !updDirty && !updOwn && updBase.source !== ""
                                            || appImageGame && updReset
    readonly property bool updCanUseEmbedded: appImageGame && (updEmbedded?.source ?? "") !== ""
        && (updOwn || updDirty) && !updReset
    function loadUpdateFields() {
        updSource = updBase.source
        updAsset = updBase.asset
        updPre = updBase.pre
        updReset = false
        updCheckedWith = ""
    }
    function useEmbeddedSource() {
        const e = updEmbedded
        updSource = e.source
        updAsset = e.asset
        updPre = e.prereleases
        updReset = updOwn
    }

    readonly property var protonChoices: {
        if (umuGame) {
            const out = umuInfo.tools.slice()
            // One a umu game has saved that umu no longer finds; a Steam game switching over just gets the list.
            const current = game.umu ? (game.proton ?? "") : ""
            if (current !== "" && !out.some(t => t.name === current))
                out.push({ name: current, displayName: qsTr("%1 (not installed)").arg(current) })
            return out
        }
        const tools = game.protonTools ?? []
        const none = protonGame ? qsTr("None (runs natively)")
                   : game.protonDefault ? qsTr("Steam's default (%1)").arg(game.protonDefault)
                   : qsTr("Steam's default")
        const out = [{ name: "", displayName: none }].concat(tools)
        const current = game.proton ?? ""
        if (current !== "" && !tools.some(t => t.name === current))
            out.push({ name: current, displayName: qsTr("%1 (not installed)").arg(current) })
        return out
    }
    // An Epic game's Heroic settings as read when Properties opened (settings, wines, presets, error), and the
    // copy the Launch tab edits.
    readonly property var heroicInfo: game.heroic ?? ({})
    property var heroicDraft: ({})
    readonly property bool heroicEdited: heroicGame && heroicInfo.settings !== undefined
                                         && JSON.stringify(heroicDraft) !== JSON.stringify(heroicInfo.settings)
    function setHeroic(key, value) {
        const next = Object.assign({}, heroicDraft)
        next[key] = value
        heroicDraft = next
    }
    // A Proton game has a prefix of its own to choose only while a Proton version runs it.
    readonly property string prefixProton: protonChoices[protonBox.currentIndex]?.name ?? ""
    readonly property bool prefixShown: protonGame && (umuGame || prefixProton !== "")
    // Close Steam and apply was clicked, and the Save it makes still has the prefix to sort out.
    property bool applyWhenSaved: false
    property bool prefixSettled: false
    readonly property PrefixSave prefixFlow: prefixSave.item as PrefixSave

    property bool steamPending: false
    readonly property bool steamEdited: onSteam
        && (launchOptionsField.text.trim() !== (game.launchOptions ?? "").trim()
            || prefixProton !== (game.proton ?? "")
            || (prefixShown && !adding && prefixField.needsSteps)
            || (protonGame && (titleField.text.trim() !== game.title || newExe !== ""
                               || startDirShown !== (game.startDir ?? ""))))
    property bool steamRunning: false
    property bool heroicPending: false
    property bool heroicRunning: false
    onHeroicEditedChanged: if (heroicEdited) heroicRunning = Library.heroicRunning()
    onSteamEditedChanged: if (steamEdited) steamRunning = GameRunner.steamRunning()

    property int lookupRequest: 0
    property int artRequest: 0
    property int browseRequest: 0
    property string browseKind
    property bool lookupPicks: false
    property var lookupCandidates: []
    property var lookupMatch: null
    property var lookupValues: ({})
    property var lookupBefore: ({})
    property var lookupFilled: ({})
    property var lookupDiffers: []
    property var lookupOpened: ({})
    property string detailedSearched
    property var lookupIds: ({})
    readonly property var fieldNames: ({ title: qsTr("Title"), description: qsTr("Description"), year: qsTr("Year"),
                                          rating: qsTr("Rating") })

    // The tabs' controls, read by show(), changes() and save().
    readonly property alias titleField: generalPage.titleField
    readonly property alias descriptionArea: generalPage.descriptionArea
    readonly property alias yearField: generalPage.yearField
    readonly property alias rating: generalPage.rating
    readonly property alias favoriteSwitch: generalPage.favoriteSwitch
    readonly property alias hoursField: generalPage.hoursField
    readonly property alias minutesField: generalPage.minutesField
    readonly property alias lastPlayedEditor: generalPage.lastPlayedEditor
    readonly property alias statusBox: generalPage.statusBox
    readonly property alias tagsEditor: generalPage.tagsEditor
    readonly property alias platformBox: launchPage.platformBox
    readonly property alias emulatorBox: launchPage.emulatorBox
    readonly property alias argsField: launchPage.argsField
    readonly property alias protonBox: launchPage.protonBox
    readonly property alias launchOptionsField: launchPage.launchOptionsField
    readonly property alias wineBox: launchPage.wineBox
    readonly property alias prefixField: launchPage.prefixField
    readonly property alias makeExecutableBox: launchPage.makeExecutableBox
    readonly property alias autoBackupBox: savesPage.autoBackupBox
    readonly property alias noSavesSwitch: savesPage.noSavesSwitch
    readonly property alias artEditor: imagesPage.artEditor
    readonly property alias mediaMenu: imagesPage.mediaMenu

    // What the tabs reach in this file.
    readonly property alias lookupStatus: lookupRow
    readonly property alias errorLabel: error
    readonly property alias folderPickerLoader: folderPicker
    readonly property alias romPickerLoader: romPicker
    readonly property alias exePickerLoader: exePicker
    readonly property alias managerMenuItem: managerMenu

    signal saved(string id)
    signal closed()
    signal message(string text)
    signal undoOffered(string text, var link)
    // A message with what to offer next, as Main.qml's toastAction takes it.
    signal actionMessage(string text, var action)
    signal failed(string title, string error)
    signal selectRequested(string id)
    signal shortcutFound(string text)
    signal dlcUnsure(string file, string fileName)
    signal installerAsked(string file, string fileName)
    signal installerRequested(string file)
    signal removed(string next)
    signal addModManagerRequested(string gameId)

    readonly property var saves: GameSaves.state.requested === game.id ? GameSaves.state : ({})
    readonly property string homePath: StandardPaths.writableLocation(StandardPaths.HomeLocation).toString().replace(/^file:\/\//, "")

    // Save locations are compared and written as the game file has them, with ~ for the home folder.
    function homeTilde(path) {
        return path.startsWith(homePath + "/") ? "~" + path.slice(homePath.length) : path
    }
    function homeAbsolute(path) {
        return path.startsWith("~/") ? homePath + path.slice(1) : path
    }

    // Same folder however it was typed: no doubled or trailing slash, ~ or absolute.
    function sameFolder(path) {
        return homeAbsolute(path).replace(/\/+/g, "/").replace(/(.)\/$/, "$1")
    }
    function savedFolder(path) {
        return homeTilde(sameFolder(path))
    }

    function changeSavePath(from, to) {
        const own = savedFolder(to)
        newSavePaths = savePathsShown.some(p => p !== from && sameFolder(p) === sameFolder(to)) ? savePathsShown.filter(p => p !== from)
                                                    : savePathsShown.map(p => p === from ? own : p)
    }

    // A path typed and not committed yet is committed before a Save. One that can't be used stops the
    // Save, on its tab, where its box says why.
    function keepPaths() {
        const page = !launchPage.keepPaths() ? 2 : !savesPage.keepPaths() ? 3 : -1
        if (page < 0)
            return true
        if (!adding)
            tab = page
        return false
    }

    function chooseSavesGame() {
        savesPicker.active = true
        const picker = savesPicker.item
        picker.gameId = game.id
        picker.gameTitle = game.title ?? ""
        picker.chosen = saves.match === "chosen" ? (saves.matched ?? "") : ""
        picker.open()
    }

    Loader {
        id: savesPicker
        active: false
        source: "SavesGamePicker.qml"
        onLoaded: (item as SavesGamePicker).failed.connect((title, error) => root.failed(title, error))
    }

    function chooseCopy() {
        copyPicker.active = true
        const picker = copyPicker.item
        picker.gameId = game.id
        picker.taken = copyRowList.map(c => c.id)
        picker.mainFor = copyMainFor
        picker.hasMain = copyMainShown !== ""
        picker.open()
    }

    Loader {
        id: copyPicker
        active: false
        source: "CopyGamePicker.qml"
        onLoaded: item.picked.connect(ids => ids.forEach(id => root.addCopy(id)))
    }

    // Links ticked or unticked here (manager id → linked), written with Save.
    property var managerLinks: ({})
    readonly property bool managerGame: !adding && ["steam", "epic", "proton", "linux"].includes(game.platform ?? "")
    readonly property var linkedManagers: managerGame ? Library.modManagers.filter(m => managerLinked(m)) : []
    readonly property var unlinkedManagers: managerGame ? Library.modManagers.filter(m => !managerLinked(m)) : []
    function managerLinked(m) {
        return managerLinks[m.id] ?? m.games.some(g => g.id === game.id)
    }
    function setManagerLinked(id, linked) {
        const next = Object.assign({}, managerLinks)
        next[id] = linked
        managerLinks = next
    }
    function saveManagerLinks() {
        const errors = []
        for (const m of Library.modManagers) {
            if (managerLinks[m.id] === undefined || managerLinks[m.id] === m.games.some(g => g.id === game.id))
                continue
            const ids = m.games.map(g => g.id).filter(id => id !== game.id)
            if (managerLinks[m.id])
                ids.push(game.id)
            const e = Library.setModManagerValue(m.id, "games", ids)
            if (e !== "")
                errors.push(e)
        }
        managerLinks = ({})
        return errors
    }

    // Link changes made in the Copies tab, written with Save: rows waiting to be linked, ids waiting to
    // be unlinked, and the copy made main ("" for no change).
    property var copyAdded: []
    property var copyUnlinked: ({})
    property string copyMain: ""
    property var copyInfo: ({})
    readonly property var copyBase: copyInfo.copies ?? []
    readonly property var copySelf: copyInfo.self ?? ({})
    readonly property string copyMainOriginal: copyBase.find(c => c.main)?.id ?? ""
    readonly property string copyMainShown: {
        if (copyMain !== "")
            return copyMain
        if (copyMainOriginal !== "")
            return copyMainOriginal
        if (copyAdded.length === 0)
            return ""
        return pairMain(copyAdded[0])
    }
    // The first link makes the pair: the Steam copy stays main, else the other game.
    function pairMain(other) {
        return copySelf.platform === "steam" && other.platform !== "steam" ? copySelf.id : other.id
    }
    // The main copy once `id` has joined.
    function copyMainFor(id) {
        return copyMainShown !== "" ? copyMainShown : pairMain(Library.copyRow(id))
    }
    // The main copy waiting to be unlinked breaks up the whole group.
    readonly property bool copyBreakAll: copyMainShown !== "" && copyUnlinked[copyMainShown] === true
    readonly property var copyRowList: {
        const rows = copyBase.length > 0 ? copyBase.slice() : copyAdded.length > 0 ? [copySelf] : []
        return rows.concat(copyAdded)
    }
    readonly property bool copiesDirty: copyAdded.length > 0 || copyMain !== "" || Object.keys(copyUnlinked).length > 0

    function copyIsDimmed(id) {
        return copyBreakAll || copyUnlinked[id] === true
    }
    function resetCopies() {
        copyAdded = []
        copyUnlinked = ({})
        copyMain = ""
    }
    function refreshCopies() {
        resetCopies()
        copyInfo = Library.copyRows(game.id)
    }
    function addCopy(id) {
        if (copyAdded.some(c => c.id === id))
            return
        copyAdded = copyAdded.concat([Library.copyRow(id)])    }
    function setCopyMain(id) {
        copyMain = id === copyMainOriginal ? "" : id
    }
    function toggleCopyUnlink(id) {
        if (copyAdded.some(c => c.id === id)) {
            copyAdded = copyAdded.filter(c => c.id !== id)
            if (copyMain === id || copyAdded.length === 0 && copyBase.length === 0)
                copyMain = ""
            return
        }
        const next = Object.assign({}, copyUnlinked)
        if (next[id])
            delete next[id]
        else
            next[id] = true
        copyUnlinked = next
    }
    // Links first (they join the group), then the new main, then the unlinks, which see that main.
    function copyChanges() {
        const ops = []
        if (!copyBreakAll)
            copyAdded.forEach(c => ops.push({ op: "link", id: c.id }))
        if (copyMain !== "")
            ops.push({ op: "main", id: copyMain })
        Object.keys(copyUnlinked).forEach(id => ops.push({ op: "unlink", id: id }))
        return ops
    }

    // 0 General, 1 Images, 2 Launch, 3 Saves & mods, 4 Copies. Adding a game has no tabs: General and Launch show together.
    property int tab: 0
    readonly property bool savesTabUsed: !adding
    readonly property var tabs: [
        { name: qsTr("General"), icon: Icons.informationLine, shown: true },
        { name: qsTr("Images"), icon: Icons.image, shown: true },
        { name: qsTr("Launch"), icon: Icons.playLargeLine, shown: true },
        { name: managerGame ? qsTr("Saves & mods") : qsTr("Saves"), icon: Icons.archiveLine, shown: savesTabUsed },
        { name: qsTr("Copies"), icon: Icons.link, shown: !adding }
    ]

    function pageShown(n) {
        return adding ? n <= 2 : tab === n
    }

    readonly property var changeTabs: ({
        title: 0, description: 0, year: 0, rating: 0, rating_source: 0, favorite: 0, play_minutes: 0, last_played: 0,
        status: 0, tags: 0, igdb: 0, steamgriddb: 0, steam_app: 0,
        media_folders: 1,
        emulator: 2, args: 2, rom: 2, launch_options: 2, proton: 2, exe: 2, installed: 2, start_dir: 2, install_dir: 2,
        prefix_dir: 2, prefix_made: 2, run_with: 2,
        update_source: 2, update_asset: 2, update_prereleases: 2,
        save_folder: 3, save_paths: 3, auto_backup: 3, no_saves: 3
    })
    // Which tabs hold unsaved changes (for Add a game: any field that differs from the empty
    // form). Empty while closed, so nothing reads the controls then.
    readonly property var dirtyTabs: {
        const dirty = [false, false, false, false, false]
        if (!dialog.opened || (!adding && game.id === undefined))
            return dirty
        for (const key of Object.keys(changes()))
            dirty[changeTabs[key] ?? 0] = true
        if (Object.keys(artEditor.pending).length > 0)
            dirty[1] = true
        if (Object.keys(tagsEditor.created).length > 0 || Object.keys(tagsEditor.recolored).length > 0)
            dirty[0] = true
        if (Object.keys(managerLinks).length > 0 && Library.modManagers.some(
                m => managerLinks[m.id] !== undefined && managerLinks[m.id] !== m.games.some(g => g.id === game.id)))
            dirty[3] = true
        if (copiesDirty)
            dirty[4] = true
        if (heroicEdited)
            dirty[2] = true
        return dirty
    }

    function stepTab(by) {
        if (adding)
            return
        for (let n = 1; n <= tabs.length; ++n) {
            const next = (tab + by * n + tabs.length * n) % tabs.length
            if (tabs[next].shown) {
                tab = next
                return
            }
        }
    }

    function openFor(id, tabIndex) {
        const g = Library.gameForEditing(id)
        if (g.id === undefined)
            return
        adding = false
        pick = ({})
        tab = tabIndex ?? 0
        show(g)
    }

    function openCopy(id) {
        if (dirtyTabs.some(d => d))
            confirmSwitch.ask(id)
        else
            openFor(id, tab)
    }

    // Escape, Cancel and the ✕ come here: edits that aren't saved are asked about first.
    function requestClose() {
        if (dirtyTabs.some(d => d))
            confirmSwitch.ask("")
        else
            dialog.close()
    }

    function openMediaFolders() {
        tab = 1
        mediaMenu.open()
    }

    // LATTIS_PREFIX's steps (TestHooks.qml), each what a click would do.
    function prefixStep(step) {
        const [name, value] = step.split("=")
        const flow = prefixFlow
        switch (name) {
        case "show":
            scroll.ScrollBar.vertical.position = Math.max(0, (launchPage.y + launchPage.height) / scroll.contentHeight
                                                             - scroll.ScrollBar.vertical.size)
            break
        case "end": scroll.ScrollBar.vertical.position = 1 - scroll.ScrollBar.vertical.size; break
        case "pick": prefixField.pick(value); break
        case "reset": prefixField.useSteamFolder(); break
        case "copy":
        case "asis": prefixField.chooseWineForScreenshot(name); break
        case "share": prefixField.shareForScreenshot(); break
        case "proton": protonBox.currentIndex = protonChoices.findIndex(c => c.name === value); break
        case "runwith": setRunWith(value); break
        case "confirm": confirmUmuSwitch(false); break
        case "help": launchPage.runWithField.helpTip.shown = true; break
        case "save": save(); break
        case "apply": closeSteamAndApply(); break
        case "move": flow?.move(); break
        case "keep": flow?.keepForScreenshot(); break
        case "cancel": flow?.cancelForScreenshot(); break
        case "launch": GameRunner.launch(value); break
        case "manager": GameRunner.launchModManager(value); break
        }
    }

    // The editor's file is an installer after all: its dialog closes and the install dialog takes over.
    function switchToInstaller() {
        const file = pick.path
        dialog.close()
        installerRequested(file)
    }

    function openForFile(file, isGame) {
        openForPick(Library.inspectRom(file), file, isGame)
    }

    // A row of the installed apps list: the form opens with the row's name and icon.
    function openForApp(app) {
        if (app.kind === "flatpak")
            openForPick(Library.inspectFlatpak(app.id), "", true)
        else
            openForPick(Object.assign(Library.inspectRom(app.id), { title: app.title, icon: app.icon }), app.id, true)
    }

    function openForPick(p, file, isGame) {
        if (p.existing !== "") {
            selectRequested(p.existing)
            message(qsTr("%1 is already in your library").arg(p.fileName))
            return
        }
        if (p.problem !== "") {
            failed(qsTr("Couldn't add %1").arg(p.fileName), p.problem)
            return
        }
        if ((p.unsureDlc ?? false) && !isGame) {
            dlcUnsure(file, p.fileName)
            return
        }
        if ((p.looksLikeInstaller ?? false) && !isGame) {
            installerAsked(file, p.fileName)
            return
        }
        if ((p.shortcut ?? 0) > 0) {
            shortcutFound(qsTr("%1 is already a Steam shortcut").arg(p.fileName))
            return
        }
        // Before `adding`: what reads the pick while adding takes it for one inspectRom() made.
        pick = p
        adding = true
        tab = 0
        platformBox.currentIndex = p.platforms.length > 0 ? 0 : -1
        const blank = { title: p.title, description: "", year: 0, rating: -1, favorite: false, status: "", tags: [],
                        emulator: "", args: [], art: {}, playMinutes: 0 }
        if (addingProgram)
            Object.assign(blank, {
                platform: "proton", exe: p.path, installPath: p.installDir, proton: p.protonVersion,
                launchOptions: p.launchOptions, protonTools: p.protonTools, protonDefault: p.protonDefault,
                steamPresets: p.steamPresets })
        else if (addingLinux)
            Object.assign(blank, {
                platform: "linux", exe: p.path, installPath: p.installDir, launchOptions: p.launchOptions,
                steamPresets: p.steamPresets })
        makeExecutableBox.checked = true
        show(blank)
        const icon = (p.icon ?? "") !== "" ? Library.appIconArt(p.icon) : ""
        if (icon !== "")
            artEditor.set("icon", icon)
    }

    function show(g) {
        game = g
        newRom = ""
        newExe = ""
        newStartDir = ""
        startDirCleared = false
        newInstallDir = ""
        prefixField.clear()
        applyWhenSaved = false
        newSavePaths = null
        newMediaFolders = null
        managerLinks = ({})
        launchPage.revertPaths()
        savesPage.revertPaths()
        resetCopies()
        copyInfo = adding ? ({}) : Library.copyRows(g.id)
        mediaMenu.close()
        form.scrollRoom = false
        if (!tabs[tab]?.shown)
            tab = 0
        titleField.text = g.title
        descriptionArea.text = g.description
        yearField.text = g.year > 0 ? String(g.year) : ""
        rating.value = g.rating
        favoriteSwitch.checked = g.favorite
        setPlayMinutes(g.playMinutes)
        lastPlayedEditor.set(g.lastPlayed)
        statusBox.currentIndex = Math.max(0, statuses.findIndex(s => s.id === g.status))
        tagsEditor.reset(g.tags)
        emulatorBox.currentIndex = Math.max(0, emulators.choices.findIndex(c => c.id === g.emulator) + 1)
        autoBackupBox.currentIndex = g.autoBackup === 1 ? 1 : g.autoBackup === 0 ? 2 : 0
        savesPage.loading = true
        noSavesSwitch.checked = g.noSaves ?? false
        savesPage.loading = false
        if (backupGame)
            GameSaves.open(g.id)
        argsField.text = Args.join(g.args)
        umuInfo = protonGame ? Library.umuChoices() : ({ tools: [], missing: "", steamFound: true, defaultRunWith: "steam" })
        runWith = !protonGame ? "steam" : adding ? (umuInfo.steamFound ? umuInfo.defaultRunWith : "umu") : (g.umu ?? false) ? "umu" : "steam"
        umuConfirmed = false
        protonBox.currentIndex = Math.max(0, protonChoices.findIndex(c => c.name === (g.proton ?? "")))
        launchOptionsField.text = g.launchOptions ?? ""
        heroicDraft = g.heroic?.settings ?? ({})
        wineBox.currentIndex = Math.max(0, (g.heroic?.wines ?? []).findIndex(w => w.wine.bin === (heroicDraft.wine?.bin ?? "")))
        loadUpdateFields()
        steamPending = (g.pendingEdits ?? "") === "steam"
        heroicPending = (g.pendingEdits ?? "") === "heroic"
        shortcutQueued = g.shortcutQueued ?? false
        steamRunning = onSteam && GameRunner.steamRunning()
        heroicRunning = heroicGame && Library.heroicRunning()
        artEditor.reset(g.art, g.artFrom)
        error.text = ""
        resetLookup()
        lookupOpened = { title: titleField.text, description: descriptionArea.text, year: yearField.text,
                         rating: fieldText("rating") }
        Metadata.reloadKeys()
        dialog.open()
        if (adding) {
            titleField.forceActiveFocus()
            titleField.selectAll()
        } else {
            dialog.contentItem.forceActiveFocus()
        }
    }

    function playMinutes() {
        return (parseInt(hoursField.text) || 0) * 60 + (parseInt(minutesField.text) || 0)
    }

    function setPlayMinutes(minutes) {
        const total = Math.max(0, Math.min(35791393 * 60 + 59, minutes))
        hoursField.text = total > 0 ? String(Math.floor(total / 60)) : ""
        minutesField.text = total > 0 ? String(total % 60).padStart(2, "0") : ""
    }

    function ratingText(value) {
        return value >= 0 ? String(value) : ""
    }
    function fieldText(key) {
        if (key === "rating")
            return ratingText(rating.value)
        return { title: titleField, description: descriptionArea, year: yearField }[key].text
    }
    function setFieldText(key, text) {
        if (key === "rating") {
            rating.value = text === "" ? -1 : Number(text)
            return
        }
        ({ title: titleField, description: descriptionArea, year: yearField })[key].text = text
    }
    function fromLookup(key, text) {
        return lookupFilled[key] !== undefined && text === lookupFilled[key]
    }

    function resetLookup() {
        Metadata.cancel(lookupRequest)
        Metadata.cancel(artRequest)
        Metadata.cancel(browseRequest)
        lookupArt.reset()
        lookupRequest = 0
        artRequest = 0
        browseRequest = 0
        lookupPicks = false
        lookupCandidates = []
        lookupMatch = null
        lookupValues = {}
        lookupBefore = {}
        lookupFilled = {}
        lookupDiffers = []
        lookupIds = {}
        tagsEditor.marked = []
        detailedSearched = ""
        lookupRow.phase = ""
    }

    function lookUp(search) {
        if (lookupRow.phase === "running") {
            Metadata.cancel(lookupRequest)
            Metadata.cancel(browseRequest)
            lookupRequest = 0
            browseRequest = 0
            lookupRow.phase = lookupMatch !== null ? "matched" : ""
            return
        }
        const title = (lookupBefore.title ?? titleField.text).trim()
        if (title === "" || !Metadata.hasIgdbKeys)
            return
        lookupPicks = search === true
        const remembered = lookupIds.igdb ?? game.igdb ?? -1
        lookupRow.title = title
        lookupRow.phase = "running"
        lookupRequest = Metadata.lookup(title, Library.igdbPlatformIds(platformId), search === true ? 0 : Math.max(0, remembered),
                                        game.steamAppId ?? 0)
    }

    function openDetailedLookup(name, everyPlatform) {
        const platforms = Library.igdbPlatformIds(platformId)
        const searched = name || detailedSearched || lookupRow.title || (lookupBefore.title ?? titleField.text).trim()
        const foundNothing = lookupRow.phase === "hint" && lookupCandidates.length === 0
        detailedLookup.active = true
        detailedLookup.item.openFor(titleField.text.trim(), platforms, searched, foundNothing || everyPlatform === true)
    }

    function useDetailedLookup() {
        if (detailedLookup.item)
            detailedLookup.item.use(detailedLookup.item.selected)
    }

    function detailedChosen(candidate, searched) {
        const title = (lookupBefore.title ?? titleField.text).trim()
        lookupPicks = false
        lookupCandidates = []
        detailedSearched = searched
        applyMatch(candidate, title !== "" && searched.toLowerCase() !== title.toLowerCase())
    }

    function lookupFinished(result) {
        lookupRequest = 0
        if (result.error !== "") {
            lookupRow.hint = result.error
            lookupRow.phase = lookupMatch !== null ? "matched" : "hint"
            if (lookupMatch !== null)
                failed(qsTr("Couldn't look up the game"), result.error)
            return
        }
        lookupCandidates = result.candidates
        if (result.candidates.length === 0) {
            lookupRow.hint = (Library.igdbPlatformIds(platformId).length > 0
                              ? qsTr("IGDB has nothing called %1 on this platform. Check the title, or search another name or platform with Detailed lookup.")
                              : qsTr("IGDB has nothing called %1. Check the title, or search another name with Detailed lookup.")).arg(lookupRow.title)
            lookupRow.phase = "hint"
        } else if (result.match >= 0 && !lookupPicks) {
            applyMatch(result.candidates[result.match])
        } else {
            lookupRow.phase = "pick"
        }
    }

    function applyMatch(candidate, keepTitle) {
        undoFill()
        const values = { title: candidate.name, description: candidate.summary, year: candidate.year > 0 ? String(candidate.year) : "",
                         rating: ratingText(candidate.rating ?? -1) }
        const before = {}
        const filled = {}
        const differs = []
        for (const key of ["title", "description", "year", "rating"]) {
            const text = fieldText(key)
            if (values[key] === "" || text.trim() === values[key])
                continue
            if (text === lookupOpened[key] && (adding || text.trim() === "") && !(key === "title" && keepTitle === true)) {
                before[key] = text
                setFieldText(key, values[key])
                filled[key] = values[key]
            } else {
                differs.push(key)
            }
        }
        lookupValues = values
        lookupBefore = before
        lookupFilled = filled
        lookupDiffers = differs
        lookupMatch = candidate
        lookupIds = steamGame ? { igdb: candidate.igdb } : { igdb: candidate.igdb, steam: candidate.steamAppId || 0 }
        tagsEditor.addSuggested(Library.igdbTags(candidate.facets ?? [], tagsEditor.names()))
        lookupRow.phase = "matched"
        if (Metadata.hasSteamGridDbKey)
            artRequest = Metadata.findArt(candidate.name, candidate.year, candidate.steamAppId || (game.steamAppId ?? 0))
    }

    function replaceToo() {
        const before = Object.assign({}, lookupBefore)
        const filled = Object.assign({}, lookupFilled)
        for (const key of lookupDiffers) {
            before[key] = fieldText(key)
            setFieldText(key, lookupValues[key])
            filled[key] = lookupValues[key]
        }
        lookupBefore = before
        lookupFilled = filled
        lookupDiffers = []
    }

    function undoFill() {
        tagsEditor.removeSuggested()
        for (const key of Object.keys(lookupBefore)) {
            if (fromLookup(key, fieldText(key)))
                setFieldText(key, lookupBefore[key])
        }
        Metadata.cancel(artRequest)
        artRequest = 0
        lookupArt.undo()
        lookupMatch = null
        lookupBefore = {}
        lookupFilled = {}
        lookupDiffers = []
        lookupIds = {}
    }

    function steamGridDbId() {
        return lookupIds.steamgriddb ?? Math.max(0, game.steamgriddb ?? 0)
    }

    function steamAppForArt() {
        if (steamGame)
            return Library.steamAppFor(game.id)
        return (lookupIds.steam ?? 0) > 0 ? lookupIds.steam : Math.max(0, game.steamApp ?? 0)
    }

    function browseArt(kind) {
        if (!Metadata.hasSteamGridDbKey)
            return
        if (!adding)
            tab = 1
        if (steamGridDbId() > 0) {
            artBrowser.active = true
            artBrowser.item.openFor(steamGridDbId(), titleField.text.trim(), kind, {}, steamAppForArt())
            return
        }
        const title = titleField.text.trim()
        if (title === "")
            return
        browseKind = kind
        lookupRow.title = title
        lookupRow.phase = "running"
        browseRequest = Metadata.findArt(title, parseInt(yearField.text) || 0, game.steamAppId ?? 0)
    }

    function chooseArt() {
        browseArt(["cover", "hero", "logo", "icon"].find(kind => artEditor.shown(kind) === "") ?? "cover")
    }

    function browseFound(result) {
        browseRequest = 0
        lookupRow.phase = lookupMatch !== null ? "matched" : ""
        if (result.error !== "") {
            lookupRow.hint = result.error
            lookupRow.phase = "hint"
            return
        }
        if (result.steamgriddb <= 0) {
            artBrowser.active = true
            artBrowser.item.openWithoutGame(lookupRow.title, browseKind, steamAppForArt())
            return
        }
        lookupIds = Object.assign({}, lookupIds, { steamgriddb: result.steamgriddb })
        browseArt(browseKind)
    }

    LookupArt {
        id: lookupArt
        artEditor: root.artEditor
        onSteamAppFound: id => root.lookupIds = Object.assign({}, root.lookupIds, { steam: id })
    }

    Connections {
        target: Metadata
        function onFinished(request, result) {
            if (request === root.lookupRequest && request !== 0) {
                root.lookupFinished(result)
            } else if (request === root.browseRequest && request !== 0) {
                root.browseFound(result)
            } else if (request === root.artRequest && request !== 0) {
                root.artRequest = 0
                if (root.lookupMatch === null)
                    return
                const found = result.error === "" && result.steamgriddb > 0
                if (found)
                    root.lookupIds = Object.assign({}, root.lookupIds, { steamgriddb: result.steamgriddb })
                if (root.adding)
                    lookupArt.fill(found ? result.steamgriddb : 0, root.steamAppForArt(), root.lookupMatch.name)
            }
        }
    }

    Connections {
        target: Library
        enabled: dialog.visible && (root.onSteam || root.heroicGame)
        function onGamesChanged() {
            const g = Library.gameForEditing(root.game.id)
            root.steamPending = (g.pendingEdits ?? "") === "steam"
            root.heroicPending = (g.pendingEdits ?? "") === "heroic"
            root.shortcutQueued = g.shortcutQueued ?? false
            root.steamRunning = root.onSteam && GameRunner.steamRunning()
            root.heroicRunning = root.heroicGame && Library.heroicRunning()
        }
    }

    function changes() {
        const out = {}
        if (titleField.text.trim() !== game.title)
            out.title = titleField.text.trim()
        if (descriptionArea.text.trim() !== game.description)
            out.description = descriptionArea.text.trim()
        const year = yearField.text === "" ? 0 : parseInt(yearField.text)
        if (year !== game.year)
            out.year = year > 0 ? year : null
        // Writing a rating clears where it came from, so a lookup's is kept by saying so again.
        const ratingFromIgdb = fromLookup("rating", ratingText(rating.value))
        if (rating.value !== game.rating) {
            out.rating = rating.value >= 0 ? rating.value : null
            if (ratingFromIgdb)
                out.rating_source = "igdb"
        } else if (ratingFromIgdb && game.ratingSource !== "igdb") {
            out.rating_source = "igdb"
        }
        if (favoriteSwitch.checked !== game.favorite)
            out.favorite = favoriteSwitch.checked
        if (!onSteam) {
            const minutes = playMinutes()
            if (minutes !== game.playMinutes)
                out.play_minutes = minutes > 0 ? minutes : null
            // A new day keeps the time of day it had (noon if it had none); the same day changes nothing.
            const played = lastPlayedEditor.value()
            const before = isNaN(game.lastPlayed) ? null : game.lastPlayed
            if (played === null && before !== null)
                out.last_played = null
            else if (played !== null && (before === null || played.toDateString() !== before.toDateString()))
                out.last_played = new Date(played.getFullYear(), played.getMonth(), played.getDate(),
                                           before?.getHours() ?? 12, before?.getMinutes() ?? 0)
        }
        const status = statuses[statusBox.currentIndex].id
        if (status !== game.status)
            out.status = status
        const tags = tagsEditor.names()
        if (tags.join("\n") !== game.tags.map(t => t.name).join("\n"))
            out.tags = tags
        for (const key of ["igdb", "steamgriddb"]) {
            if (lookupIds[key] !== undefined && lookupIds[key] !== (game[key] ?? -1))
                out[key] = lookupIds[key]
        }
        if (!steamGame && lookupIds.steam !== undefined && lookupIds.steam !== Math.max(0, game.steamApp ?? 0))
            out.steam_app = lookupIds.steam
        if (romGame) {
            if (emulatorId !== game.emulator)
                out.emulator = emulatorId
            const args = Args.split(argsField.text)
            if (Args.join(args) !== Args.join(game.args))
                out.args = args
            if (newRom !== "")
                out.rom = newRom
        }
        if (onSteam || umuGame || linuxGame) {
            // Compared trimmed: Steam's own can start with a space (" mangohud %command%"), which
            // isn't a change to write back.
            const options = launchOptionsField.text.trim()
            if (options !== (game.launchOptions ?? "").trim())
                out.launch_options = options
        }
        if (onSteam || umuGame) {
            const proton = protonChoices[protonBox.currentIndex]?.name ?? ""
            if (proton !== (game.proton ?? ""))
                out.proton = proton
        }
        if (protonGame && runWith !== (game.umu ? "umu" : "steam"))
            out.run_with = runWith
        if (prefixShown && prefixField.pending !== null && (adding || prefixField.folder !== (game.prefixDir ?? ""))) {
            out.prefix_dir = prefixField.folder
            // A copy made just now is a folder Lattis created.
            if (prefixField.pending.made)
                out.prefix_made = prefixField.pending.made
        }
        if (programGame) {
            if (newExe !== "") {
                out.exe = newExe
                if (game.uninstalled)
                    out.installed = null
            }
            if (startDirShown !== (game.startDir ?? ""))
                out.start_dir = startDirShown !== "" ? startDirShown : null
            if (newInstallDir !== "")
                out.install_dir = newInstallDir
        }
        if (appImageGame && updReset) {
            out.update_source = null
            out.update_asset = null
            out.update_prereleases = null
        } else if (appImageGame && updDirty) {
            out.update_source = updSource.trim() !== "" ? updSource.trim() : null
            out.update_asset = updAsset.trim() !== "" ? updAsset.trim() : null
            out.update_prereleases = updPre ? true : null
        }
        if (!adding && newSavePaths !== null) {
            out.save_paths = newSavePaths.length > 0 ? newSavePaths : null
            out.save_folder = null
        }
        if (backupGame) {
            const choice = [-1, 1, 0][autoBackupBox.currentIndex]
            if (choice !== (game.autoBackup ?? -1))
                out.auto_backup = choice < 0 ? null : choice === 1
            if (noSavesSwitch.checked !== (game.noSaves ?? false))
                out.no_saves = noSavesSwitch.checked ? true : null
        }
        if (mediaGame && newMediaFolders !== null)
            out.media_folders = newMediaFolders
        return out
    }

    function closeSteamAndApply() {
        applyWhenSaved = true
        save()
        if (!dialog.opened)
            applySteam()
        else if (!(prefixFlow?.busy ?? false)) // it said why it didn't save
            applyWhenSaved = false
    }

    function applySteam() {
        if (!applyWhenSaved)
            return
        applyWhenSaved = false
        const e = GameRunner.closeSteamAndApply()
        if (e !== "")
            failed(qsTr("Couldn't apply the Steam changes"), e)
    }

    // The prefix's question, move or copy come before the rest of the Save, which prefixReady() goes on with.
    function savePrefix() {
        const busy = adding ? "" : GameRunner.prefixBusy(game.id)
        const refused = busy !== "" ? busy
                      : prefixField.folder !== "" && Library.setsPrefix(launchOptionsField.text)
                        ? qsTr("Remove STEAM_COMPAT_DATA_PATH from the launch options first") : ""
        if (refused !== "") {
            error.text = refused
            tab = 2
            return
        }
        error.text = ""
        prefixSave.active = true
        prefixFlow.begin({ id: game.id ?? "", title: adding ? titleField.text.trim() : game.title,
                           folder: prefixField.folder, kind: prefixField.pending.kind,
                           source: prefixField.pending.source ?? "", launchOptions: launchOptionsField.text,
                           adding: adding })
    }

    function prefixReady(done) {
        if (done.copied !== undefined)
            prefixField.settle(done.copied)
        const title = game.title
        if (done.moved) {
            // Written already; the rest of the form stays as it is.
            const now = Library.gameForEditing(game.id)
            prefixField.clear()
            // A new game object rebuilds the lists made from it, which would drop what's picked in them.
            const boxes = [protonBox, autoBackupBox]
            const picked = boxes.map(box => box.currentIndex)
            game = Object.assign({}, game, { prefixDir: now.prefixDir, prefixMade: now.prefixMade,
                                             launchOptions: now.launchOptions, exe: now.exe, exePath: now.exePath,
                                             startDir: now.startDir, installDir: now.installDir,
                                             savePaths: now.savePaths, mediaFolders: now.mediaFolders })
            // What was picked here before the move would otherwise write the old folder back.
            const moved = path => Library.movedPath(String(path))
            if (newExe !== "")
                newExe = moved(newExe)
            if (newStartDir !== "")
                newStartDir = moved(newStartDir)
            if (newInstallDir !== "")
                newInstallDir = moved(newInstallDir)
            if (newSavePaths !== null)
                newSavePaths = newSavePaths.map(moved)
            if (newMediaFolders !== null)
                newMediaFolders = newMediaFolders.map(moved)
            boxes.forEach((box, i) => box.currentIndex = picked[i])
            applyWhenSaved = false
        }
        const others = done.moved && dirtyTabs.some(d => d)
        prefixSettled = true
        save()
        prefixSettled = false
        // With more to save, its own message and Undo stay.
        if (done.moved && !others) {
            const folder = game.prefixDir ?? ""
            actionMessage(qsTr("%1's prefix moved").arg(title), folder === "" ? null : { kind: "openPath", path: folder })
        }
        if (!dialog.opened)
            applySteam()
    }

    function closeHeroicAndApply() {
        save()
        if (dialog.opened) // it said why it didn't save
            return
        const e = GameRunner.closeHeroicAndApply()
        if (e !== "")
            failed(qsTr("Couldn't apply the Heroic changes"), e)
    }

    // The Run with toggle: the Proton version stays when umu-launcher has it too, else the version that suits.
    function setRunWith(id) {
        const before = protonChoices[protonBox.currentIndex]?.name ?? ""
        runWith = id
        const i = protonChoices.findIndex(c => c.name === before)
        protonBox.currentIndex = i >= 0 ? i : id === "umu" ? 0
                                                         : Math.max(0, protonChoices.findIndex(c => c.name === (game.proton ?? "")))
    }

    // The question's answer: Steam has to be closed to take the shortcut out.
    function confirmUmuSwitch(closeSteam) {
        umuConfirmed = true
        if (closeSteam)
            closeSteamAndApply()
        else
            save()
    }

    function save() {
        if (!keepPaths())
            return
        if (!adding && protonGame && runWith === "umu" && !game.umu && umuInfo.steamFound && !umuConfirmed) {
            umuPrompt.active = true
            (umuPrompt.item as UmuSwitchPrompt).ask(game, GameRunner.steamRunning())
            return
        }
        if (titleField.text.trim() === "") {
            error.text = qsTr("A game needs a title")
            tab = 0
            titleField.forceActiveFocus()
            return
        }
        const played = lastPlayedEditor.value()
        if (!onSteam && (played === undefined || played > new Date())) {
            error.text = played === undefined ? qsTr("Last played needs a day, a month and a four-digit year, or none of them")
                                              : qsTr("Last played can't be in the future")
            tab = 0
            lastPlayedEditor.edit()
            return
        }
        if (adding && platformId === "") {
            error.text = qsTr("Choose the game's platform")
            tab = 2
            platformBox.forceActiveFocus()
            return
        }
        if (prefixShown && prefixField.needsSteps && !prefixSettled) {
            savePrefix()
            return
        }
        // New tags and colors first, so the game's tags have their colors when it's saved.
        const errors = tagsEditor.apply()
        const values = changes()
        let id = game.id
        if (adding) {
            delete values.title // given on its own; it makes the id
            if (addingProgram) {
                values.launch_options = launchOptionsField.text.trim()
                values.proton = protonChoices[protonBox.currentIndex]?.name ?? ""
            } else if (addingLinux) {
                values.launch_options = launchOptionsField.text.trim()
                if (pick.flatpak)
                    values.flatpak = pick.flatpak
                if (!pick.executable)
                    values.makeExecutable = makeExecutableBox.checked
            }
            const added = Library.addGame(pick.path, platformId, titleField.text.trim(), values, artEditor.picked())
            id = added.id
            if (added.error !== "")
                errors.push(added.error)
            if (id === "") {
                error.text = errors.join("\n")
                return
            }
            // Added. Anything else that went wrong (art) keeps the dialog open to say so,
            // now editing the new game.
            adding = false
            game = Library.gameForEditing(id)
            artEditor.reset(game.art)
            tagsEditor.reset(game.tags)
        } else {
            // Art first: the Save's Undo is taken when saveGame() finishes, and covers the art.
            Library.beginEditUndo(id)
            errors.push(...artEditor.apply(id))
            // Joins the Undo taken above, so one Undo puts the links back with the rest.
            const copyOps = copyChanges()
            const copyError = copyOps.length > 0 ? Library.applyCopyChanges(id, copyOps) : ""
            if (copyError !== "")
                errors.push(copyError)
            const e = Library.saveGame(id, values)
            if (e !== "") {
                // Nothing was kept: saveGame put the art and the links back, and the editor still holds them.
                error.text = errors.concat([e]).join("\n")
                return
            }
            if (copyOps.length > 0 && copyError === "")
                refreshCopies()
            errors.push(...saveManagerLinks())
            if (heroicEdited) {
                const heroicError = Library.saveHeroicSettings(id, heroicDraft)
                if (heroicError !== "")
                    errors.push(heroicError)
            }
        }
        if (values.auto_backup === true && !romGame)
            SavesSettings.ensureManifest()
        saved(id)
        error.text = errors.join("\n")
        if (errors.length === 0)
            dialog.close()
    }

    function openFolder() {
        const e = GameRunner.openFolder(game.id)
        if (e !== "")
            failed(qsTr("Couldn't open the folder"), e)
    }

    // An emulated ROM game's Uninstall moves its ROM file to the trash, if the file is there.
    readonly property bool romUninstallable: !programGame && (game.rom ?? false) && (game.launcher ?? "") === ""
        && (game.romPath ?? "") !== "" && (Library.romUninstallInfo(game.id ?? "").fileName ?? "") !== ""
    readonly property bool uninstallable: !adding && (game.platform === "steam" ? (game.steamUninstallable ?? false)
                                                      : game.platform === "epic" ? (game.installed ?? false)
                                                      : flatpakGame ? game.flatpakScope === "user"
                                                      : programGame ? true : romUninstallable)

    function unhide() {
        const e = Library.unhideGame(game.id)
        if (e !== "") {
            error.text = e
            return
        }
        dialog.close()
    }

    function nextGame() {
        const id = game.id
        const row = Library.rowOfGame(id)
        let next = Library.gameIdAt(Library.nextGameRow(row, 1))
        if (next === "" || next === id)
            next = Library.gameIdAt(Library.nextGameRow(row, -1))
        return next === id ? "" : next
    }

    function uninstall() {
        if (game.platform === "steam") {
            confirmUninstall.next = nextGame()
            confirmUninstall.ask(game)
            return
        }
        if (game.platform === "epic") {
            epicUninstall.active = true
            epicUninstall.next = nextGame()
            epicUninstall.item.ask(game)
            return
        }
        if (!programGame) {
            romUninstall.active = true
            romUninstall.next = nextGame()
            romUninstall.item.ask(game)
            return
        }
        protonUninstall.active = true
        protonUninstall.next = nextGame()
        protonUninstall.item.ask(game)
    }

    // LATTIS_REMOVE's argument (TestHooks.qml).
    function removeForScreenshot(what) {
        if (what === "hide")
            confirmHide.open()
        else if (what === "remove")
            confirmRemove.ask(game, nextGame())
        else
            removeButton.clicked()
    }

    // LATTIS_UNINSTALL_STEPS's steps (TestHooks.qml), on the Proton game's dialog.
    function uninstallStep(step) {
        (protonUninstall.item as ProtonUninstall)?.stepForScreenshot(step)
    }

    function hide() {
        const next = nextGame()
        const e = Library.removeGame(game.id, false)
        if (e !== "") {
            error.text = e
            return
        }
        dialog.close()
        removed(next)
    }

    AppDialog {
        id: dialog

        carded: true
        size: "large"
        title: root.adding ? qsTr("Add a game") : qsTr("Properties")
        width: Math.min(Theme.gameEditor.width, parent.width - 2 * Theme.layout.margin)
        height: Math.min(root.adding ? implicitHeight : Theme.gameEditor.height, parent.height * Theme.gameEditor.maxHeight)
        closePolicy: Popup.NoAutoClose
        guarded: true
        onCloseRequested: root.requestClose()
        onClosed: {
            confirmHide.close()
            confirmRemove.close()
            confirmSwitch.close()
            root.prefixFlow?.close()
            confirmUninstall.close()
            if (romUninstall.item)
                romUninstall.item.close()
            if (protonUninstall.item)
                protonUninstall.item.close()
            if (epicUninstall.item)
                epicUninstall.item.close()
            root.resetLookup()
            launchPage.forgetUpdates()
            Metadata.discardDownloads()
            root.closed()
        }

        // A click on no field takes the focus from the one that has it. The form needs its
        // own handler: the ScrollView takes the clicks inside it.
        TapHandler { onTapped: dialog.contentItem.forceActiveFocus() }

        Shortcut {
            sequence: "Ctrl+Tab"
            enabled: dialog.opened && !root.adding
            onActivated: root.stepTab(1)
        }
        Shortcut {
            sequence: "Ctrl+Shift+Tab"
            enabled: dialog.opened && !root.adding
            onActivated: root.stepTab(-1)
        }

        LookupRow {
            id: lookupRow
            Layout.fillWidth: true
            match: root.lookupMatch
            candidates: root.lookupCandidates
            differs: root.lookupDiffers.map(key => root.fieldNames[key])
            filledAny: Object.keys(root.lookupFilled).length > 0 || root.tagsEditor.marked.length > 0
                       || lookupArt.filledAny
            gettingArt: lookupArt.busy || (root.adding && root.artRequest !== 0)
            canChooseArt: Metadata.hasSteamGridDbKey
            onChooseArt: root.chooseArt()
            onCancel: root.lookUp()
            onUndo: {
                root.undoFill()
                phase = ""
            }
            onNotThisGame: {
                if (root.lookupCandidates.length > 1) {
                    phase = "pick"
                } else {
                    root.undoFill()
                    root.lookUp(true)
                }
            }
            onReplaceToo: root.replaceToo()
            onPicked: candidate => root.applyMatch(candidate)
            onNoneOfThese: {
                root.undoFill()
                phase = ""
            }
            onNotOnIgdb: {
                root.undoFill()
                root.lookupIds = root.steamGame ? { igdb: 0 } : { igdb: 0, steam: 0 }
                hint = qsTr("Marked as not on IGDB; saving remembers it, so looking up missing info skips this game.")
                phase = "hint"
            }
            onDetailedLookup: root.openDetailedLookup()
            onDismissed: phase = ""
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.gameEditor.railGap

            Item {
                id: rail
                visible: !root.adding
                Layout.preferredWidth: Theme.gameEditor.railWidth
                Layout.fillHeight: true
                activeFocusOnTab: true
                // A click gives the rail focus for the arrow keys but draws no ring.
                property bool clicked: false
                onActiveFocusChanged: if (!activeFocus) clicked = false
                Keys.onUpPressed: { clicked = false; root.stepTab(-1) }
                Keys.onDownPressed: { clicked = false; root.stepTab(1) }

                Surface {
                    anchors.fill: parent
                    radius: Theme.gameEditor.railRadius
                    fillOpacity: Theme.frost.enabled ? Theme.frost.cardTint : 1
                    fill: Theme.gameEditor.railBackground
                    fillEnd: Theme.gameEditor.railBackgroundEnd
                    direction: Theme.controls.gradientDirection
                    border.color: Theme.gameEditor.railBorder
                    border.width: Theme.gameEditor.railBorderWidth
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: Theme.gameEditor.railPadding
                    spacing: Theme.gameEditor.railSpacing

                    Repeater {
                        model: root.tabs

                        Surface {
                            id: tabItem
                            required property var modelData
                            required property int index
                            readonly property bool selected: root.tab === index

                            visible: modelData.shown
                            Layout.fillWidth: true
                            Layout.alignment: Qt.AlignTop
                            Layout.preferredHeight: Theme.gameEditor.railItemHeight
                            radius: Theme.gameEditor.railItemRadius
                            fill: selected ? Theme.gameEditor.railSelectedBackground
                                : tabMouse.containsMouse ? Theme.controls.hover
                                : Qt.alpha(Theme.controls.hover, 0)
                            fillEnd: selected ? Theme.gameEditor.railSelectedBackgroundEnd
                                   : tabMouse.containsMouse ? Theme.controls.hover
                                   : Qt.alpha(Theme.controls.hover, 0)
                            direction: Theme.controls.gradientDirection
                            border.color: Theme.gameEditor.railFocusRing
                            border.width: selected && rail.activeFocus && !rail.clicked
                                          ? Theme.gameEditor.railFocusRingWidth : 0

                            Behavior on fill { enabled: Motion.fades; MotionColor {} }
                            Behavior on fillEnd { enabled: Motion.fades; MotionColor {} }

                            Rectangle {
                                // Its text is what the UI tests find, and the tooltip's.
                                readonly property string text: qsTr("Unsaved changes in %1").arg(tabItem.modelData.name)
                                visible: root.dirtyTabs[tabItem.index] ?? false
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.right: parent.right
                                anchors.rightMargin: Theme.layout.spacing
                                width: Theme.gameEditor.changedDotSize
                                height: width
                                radius: width / 2
                                color: tabItem.selected ? Theme.gameEditor.changedDotSelected : Theme.gameEditor.changedDot
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: Theme.layout.spacing
                                anchors.rightMargin: (root.dirtyTabs[tabItem.index] ?? false) ? 12 + Theme.gameEditor.changedDotSize + 6 : 10
                                spacing: Theme.layout.spacing

                                Icon {
                                    path: tabItem.modelData.icon
                                    size: Theme.gameEditor.railIconSize
                                    color: tabItem.selected ? Theme.gameEditor.railSelectedText : Theme.gameEditor.railText

                                    Behavior on color { enabled: Motion.fades; MotionColor {} }
                                }

                                PlainLabel {
                                    Layout.fillWidth: true
                                    text: tabItem.modelData.name
                                    color: tabItem.selected ? Theme.gameEditor.railSelectedText : Theme.gameEditor.railText
                                    elide: Text.ElideRight
                                    font.weight: tabItem.selected ? Theme.font.onAccentWeight : Font.Normal

                                    Behavior on color { enabled: Motion.fades; MotionColor {} }
                                }
                            }

                            MouseArea {
                                id: tabMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.tab = tabItem.index
                                    rail.forceActiveFocus()
                                    rail.clicked = true
                                }
                            }
                        }
                    }

                    Item { Layout.fillHeight: true }
                }
            }

            ScrollView {
                id: scroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                implicitHeight: form.implicitHeight
                contentWidth: availableWidth
                clip: true

                // Beside the cards, not over them: the form makes room while it shows, so the
                // cards line up with the buttons below when nothing scrolls.
                ScrollBar.vertical: SettingsScrollBar {
                    id: scrollBar
                    parent: scroll
                    x: scroll.width - width
                    y: scroll.topPadding
                    height: scroll.availableHeight
                }

                ColumnLayout {
                    id: form

                    // Kept once the scroll bar has shown on this page: content that only overflows at the
                    // narrower width would otherwise hide the bar, widen, fit, and show it again, without end.
                    property bool scrollRoom: false
                    Connections {
                        target: scrollBar
                        function onVisibleChanged() { if (scrollBar.visible) form.scrollRoom = true }
                    }
                    Connections {
                        target: root
                        function onTabChanged() { form.scrollRoom = false }
                    }
                    // A page that was taller for a moment (a list still loading) must not leave the gap behind: the
                    // narrow height is never less than the wide one, so if even that fits, the room can go without a loop.
                    onImplicitHeightChanged: {
                        if (scrollRoom && !scrollBar.visible && implicitHeight <= scroll.availableHeight)
                            scrollRoom = false
                    }

                    width: scroll.availableWidth - (scrollRoom || scrollBar.visible ? scrollBar.width + Theme.layout.spacing : 0)
                    spacing: Theme.gameEditor.cardSpacing

                    TapHandler { onTapped: dialog.contentItem.forceActiveFocus() }

                    EditorGeneralPage {
                        id: generalPage
                        editor: root
                        visible: root.pageShown(0)
                    }

                    EditorLaunchPage {
                        id: launchPage
                        editor: root
                        visible: root.pageShown(2)
                    }

                    EditorImagesPage {
                        id: imagesPage
                        editor: root
                        visible: root.pageShown(1)
                    }

                    EditorSavesPage {
                        id: savesPage
                        editor: root
                        visible: root.pageShown(3)
                    }

                    EditorCopiesPage {
                        id: copiesPage
                        editor: root
                        visible: root.pageShown(4)
                    }
                }
            }
        }

        Label {
            id: error
            visible: text !== ""
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.gameEditor.errorColor
        }

        footerStart: [
            SettingsButton {
                visible: !root.adding
                text: (root.game.hidden ?? false) ? qsTr("Unhide") : qsTr("Hide")
                onClicked: {
                    if (root.game.hidden ?? false)
                        root.unhide()
                    else
                        confirmHide.open()
                }
            },
            SettingsButton {
                id: removeButton
                visible: !root.adding
                text: qsTr("Remove")
                danger: true
                iconPath: root.uninstallable ? Icons.chevronDown : ""
                iconTrailing: true
                iconSize: Math.round(Theme.controls.iconSize * 0.75)
                iconRotation: removeMenu.showing ? 180 : 0
                onClicked: {
                    if (root.uninstallable)
                        removeMenu.toggle(removeButton, 0, 0)
                    else
                        confirmRemove.ask(root.game, root.nextGame())
                }

                SettingsMenu {
                    id: removeMenu
                    pops: true
                    popDirection: "up"
                    above: true

                    SettingsMenuItem {
                        iconPath: Icons.minusCircle
                        danger: true
                        text: qsTr("Remove from Lattis")
                        hint: qsTr("Keeps the game files")
                        onTriggered: Qt.callLater(() => confirmRemove.ask(root.game, root.nextGame()))
                    }
                    SettingsMenuItem {
                        iconPath: Icons.deleteBin6Line
                        danger: true
                        text: qsTr("Uninstall")
                        hint: qsTr("Deletes the game files")
                        onTriggered: Qt.callLater(() => root.uninstall())
                    }
                }
            }
        ]
        footer: [
            SettingsButton {
                text: qsTr("Cancel")
                onClicked: root.requestClose()
            },
            SettingsButton {
                text: root.adding ? qsTr("Add") : qsTr("Save")
                primary: true
                // A click leaves a typed path its focus, so save() is the one to commit it and can stop.
                focusPolicy: Qt.TabFocus
                enabled: !root.adding || root.platformId !== ""
                onClicked: root.save()
            }
        ]

        AppDialog {
            id: confirmHide

            carded: false
            scrimTarget: dialog.background
            title: qsTr("Hide %1?").arg(root.game.title ?? "")
            onOpened: hideCancel.forceActiveFocus()

            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.gameEditor.labelColor
                text: qsTr("It leaves your list. Unhide it in Settings → Library.")
            }

            footer: [
                SettingsButton {
                    id: hideCancel
                    text: qsTr("Cancel")
                    onClicked: confirmHide.close()
                },
                SettingsButton {
                    text: qsTr("Hide")
                    primary: true
                    onClicked: {
                        confirmHide.close()
                        root.hide()
                    }
                }
            ]
        }
    }

    RemoveGameDialog {
        id: confirmRemove
        scrimTarget: dialog.background
        onFailed: text => error.text = text
        onRemoved: next => {
            dialog.close()
            root.removed(next)
        }
    }

    AppDialog {
        id: confirmSwitch

        // Empty while it asks about closing, not about opening another copy.
        property string target: ""
        readonly property bool closing: target === ""
        function ask(id) {
            target = id
            open()
        }

        carded: false
        scrimTarget: dialog.background
        title: qsTr("Discard your changes?")
        onOpened: keepEditing.forceActiveFocus()

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.gameEditor.labelColor
            text: confirmSwitch.closing
                  ? (root.adding ? qsTr("This game has changes you haven't saved. Closing drops them.")
                                 : qsTr("This copy has changes you haven't saved. Closing drops them."))
                  : qsTr("This copy has changes you haven't saved. Opening the other copy drops them.")
        }

        footer: [
            SettingsButton {
                id: keepEditing
                text: qsTr("Keep editing")
                onClicked: confirmSwitch.close()
            },
            SettingsButton {
                text: confirmSwitch.closing ? qsTr("Discard and close") : qsTr("Discard and open")
                danger: true
                onClicked: {
                    confirmSwitch.close()
                    if (confirmSwitch.closing)
                        dialog.close()
                    else
                        root.openFor(confirmSwitch.target, root.tab)
                }
            }
        ]
    }

    Loader {
        id: prefixSave
        active: false
        sourceComponent: PrefixSave {
            onReady: done => root.prefixReady(done)
            onAbandoned: text => {
                root.applyWhenSaved = false
                root.tab = root.adding ? root.tab : 2
                error.text = text
            }
            onMessage: text => root.message(text)
        }
    }

    ModManagerMenu {
        id: managerMenu
        managers: root.unlinkedManagers
        popDirection: "right"
        onChosen: id => root.setManagerLinked(id, true)
    }

    SteamUninstallPrompt {
        id: confirmUninstall
        scrimTarget: dialog.background
        onFailed: (title, text) => error.text = text
        onDone: removedGame => {
            dialog.close()
            if (removedGame)
                root.removed(confirmUninstall.next)
        }
    }

    Loader {
        id: epicUninstall
        property string next: ""
        active: false
        sourceComponent: EpicUninstall {
            scrimTarget: dialog.background
            onDone: removedGame => {
                dialog.close()
                if (removedGame)
                    root.removed(epicUninstall.next)
            }
        }
    }

    Loader {
        id: romUninstall
        property string next: ""
        active: false
        sourceComponent: RomUninstall {
            scrimTarget: dialog.background
            onDone: removedGame => {
                dialog.close()
                if (removedGame)
                    root.removed(romUninstall.next)
            }
        }
    }

    Loader {
        id: umuPrompt
        active: false
        sourceComponent: UmuSwitchPrompt {
            onConfirmed: closeSteam => root.confirmUmuSwitch(closeSteam)
        }
    }

    Loader {
        id: protonUninstall
        property string next: ""
        active: false
        sourceComponent: ProtonUninstall {
            scrimTarget: dialog.background
            onDone: removedGame => {
                dialog.close()
                if (removedGame)
                    root.removed(protonUninstall.next)
            }
        }
    }

    Loader {
        id: artBrowser
        active: false
        sourceComponent: ArtBrowser {
            onGamePicked: id => root.lookupIds = Object.assign({}, root.lookupIds, { steamgriddb: id })
            onSteamAppFound: id => root.lookupIds = Object.assign({}, root.lookupIds, { steam: id })
            onChosen: files => {
                for (const kind of Object.keys(files))
                    root.artEditor.set(kind, files[kind])
            }
        }
    }

    Loader {
        id: detailedLookup
        active: false
        sourceComponent: DetailedLookup {
            onChosen: (candidate, searched) => root.detailedChosen(candidate, searched)
        }
    }

    Loader {
        id: romPicker
        active: false
        sourceComponent: RomFileDialog {
            title: (root.locating ? qsTr("Locate the ROM of %1") : qsTr("Change the ROM of %1"))
                       .arg(root.game.title ?? "")
            onPicked: file => root.newRom = file
            onClosed: romPicker.active = false
        }
    }

    Loader {
        id: exePicker
        active: false
        sourceComponent: ProgramDialog {
            title: qsTr("The program of %1").arg(root.game.title ?? "")
            nameFilters: root.linuxGame
                         ? [qsTr("Linux programs (*.sh *.x86_64 *.x86 *.AppImage *.appimage *.bin)"), qsTr("All files (*)")]
                         : [qsTr("Windows programs (*.exe)"), qsTr("All files (*)")]
            onPicked: path => root.newExe = path
            onClosed: exePicker.active = false
        }
    }

    LazyFolderDialog {
        id: folderPicker
        property string target
        function pickFor(what) {
            target = what
            active = true
        }
        title: folderPicker.target === "install" ? qsTr("The install folder of %1").arg(root.game.title ?? "")
             : folderPicker.target === "saves" ? qsTr("A save location of %1").arg(root.game.title ?? "")
             : folderPicker.target === "media" ? qsTr("A media folder of %1").arg(root.game.title ?? "")
             : qsTr("The folder %1 starts in").arg(root.game.title ?? "")
        onPicked: path => {
            if (folderPicker.target === "install") {
                root.newInstallDir = path
            } else if (folderPicker.target === "saves") {
                const own = root.savedFolder(path)
                if (!root.savePathsShown.some(p => root.sameFolder(p) === root.sameFolder(path)))
                    root.newSavePaths = root.savePathsShown.concat([own])
            } else if (folderPicker.target === "media") {
                if (!root.mediaFoldersShown.includes(path))
                    root.newMediaFolders = root.mediaFoldersShown.concat([path])
            } else {
                root.newStartDir = path
                root.startDirCleared = false
            }
        }
    }
}
